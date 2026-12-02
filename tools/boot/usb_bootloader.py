import argparse
import os
import shlex
import struct
import subprocess
import sys
import tempfile
import time

try:
    import serial
    from tqdm import tqdm
    from xmodem import XMODEM1k
except ImportError:
    print("[ERROR] Dependant modules not installed, use below pip command to install them. MAKE sure proxy for pip is setup if needed.")
    print("")
    print("python -m pip install pyserial tqdm xmodem --proxy={http://your proxy server:port or leave blank if no proxy}")
    sys.exit(1)

# ===== DEBUG CONFIGURATION =====
VERBOSE = False


def debug_log(message, level="DEBUG"):
    if VERBOSE:
        print("[DEBUG LOG] {}".format(message))


def info_log(message):
    print("[INFO] {}".format(message))

# ================================


SBL_DFU_MAGIC = 0xBF0000BF
SBL_DFU_MSG_METADATA = 0x01
SBL_DFU_MSG_SEGMENT = 0x02
SBL_DFU_MSG_IMG_TRANSFER_DONE = 0x03
SBL_DFU_MSG_TRANSFER_COMPLETED = 0x04

DFU_INTERFACE_DEFAULT = 0
DFU_ALT_SETTING_DEFAULT = 0
ROM_DFU_TRANSFER_SIZE = 512
DFU_TRANSFER_SIZE_DEFAULT = 4096
DFU_TRANSFER_SIZE_MAX = 4096
DFU_TRANSFER_SIZE_GRANULARITY = 64
DFU_ENUMERATION_TIMEOUT_SEC = 60
DFU_ENUMERATION_POLL_INTERVAL_SEC = 0.02
DFU_POST_OBJECT_READY_TIMEOUT_SEC = 1
DFU_FINAL_TRANSFER_TIMEOUT_SEC = 3
DFU_POST_OBJECT_POLL_INTERVAL_SEC = 0.02
DFU_TRANSIENT_RETRY_COUNT = 5
DFU_RETRY_DELAY_SEC = 0.5
BOOTLOADER_BOOT_UP_SETTLE_DELAY_SEC = 1

DFU_FATAL_OUTPUT_MARKERS = (
    "no such file or directory",
)

DFU_TRANSIENT_STATUS_MARKERS = (
    "unable to read dfu status after completion",
)

DFU_TRANSIENT_RETRYABLE_MARKERS = (
    "cannot set alternate interface",
)

BOOTLOADER_UNIFLASH_STATUS_LOAD_SUCCESS = 0x53554343
BOOTLOADER_UNIFLASH_STATUS_LOAD_FAIL = 0x4641494C
BOOTLOADER_UNIFLASH_STATUS_APPIMAGE_SIZE_EXCEEDED = 0x45584344

ELFCLASS_32 = 1
ELFCLASS_64 = 2
PT_LOAD = 1
PT_NOTE = 4

SEGMENT_MAP_NOTE_TYPE = 0xBBBB7777
ENCRYPTION_OID = bytes([0x06, 0x09, 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x26, 0x01, 0x04])
DFU_OBJECT_BUFFER_SIZE = 0x2000
SBL_DFU_HEADER_SIZE = struct.calcsize("<I I I I I I I I I")
DFU_MAX_OBJECT_PAYLOAD = DFU_OBJECT_BUFFER_SIZE - SBL_DFU_HEADER_SIZE


SCRIPT_DIR = os.path.abspath(os.path.dirname(__file__))
TOOLS_BOOT_DIR = os.path.abspath(os.path.join(SCRIPT_DIR, os.pardir))
SDK_ROOT = os.path.abspath(os.path.join(TOOLS_BOOT_DIR, os.pardir, os.pardir))
SDK_DFU_UTILITY_DIR = os.path.join(TOOLS_BOOT_DIR, "usb_dfu_utility")


def parse_cli_args():
    parser = argparse.ArgumentParser(
        description="MCU+ SDK cfg-driven USB bootloader utility for SBL DFU flows",
    )
    parser.add_argument(
        "-p",
        "--serial-port",
        dest="serial_port",
        required=False,
        help="UART serial port used when the selected bootstrap path is UART",
    )
    parser.add_argument(
        "--cfg",
        required=True,
        help="Config file containing --soc, --bootloader/--flash-writer and one or more --file entries",
    )
    parser.add_argument(
        "--use-sdk-utility",
        action="store_true",
        help="Use the dfu-util binary packaged in the SDK",
    )
    parser.add_argument(
        "--session-id",
        type=lambda value: int(value, 0),
        default=None,
        help="Override the generated SBL DFU session id",
    )
    parser.add_argument(
        "--verbose",
        action="store_true",
        help="Enable verbose output",
    )
    return parser.parse_args()


def resolve_input_path(path_value, config_dir=None):
    candidates = []
    if os.path.isabs(path_value):
        candidates.append(path_value)
    else:
        candidates.append(os.path.abspath(path_value))
        if config_dir is not None:
            candidates.append(os.path.abspath(os.path.join(config_dir, path_value)))
        candidates.append(os.path.abspath(os.path.join(TOOLS_BOOT_DIR, path_value)))
        candidates.append(os.path.abspath(os.path.join(SCRIPT_DIR, path_value)))
        candidates.append(os.path.abspath(os.path.join(SDK_ROOT, path_value)))

    seen = set()
    for candidate in candidates:
        if candidate in seen:
            continue
        seen.add(candidate)
        debug_log("  Checking: {}".format(candidate), level="DEBUG")
        if os.path.exists(candidate):
            debug_log("  Resolved to: {}".format(candidate), level="DEBUG")
            return candidate

    return None


class BootConfig:
    def __init__(self, config_path):
        self.config_path = config_path
        self.config_dir = os.path.dirname(config_path)
        self.soc = None
        self.bootloader = None
        self.bootloader_display = None
        self.files = []
        self.file_displays = []
        self.interface = DFU_INTERFACE_DEFAULT
        self.alt_setting = DFU_ALT_SETTING_DEFAULT
        self.transfer_size = DFU_TRANSFER_SIZE_DEFAULT


def parse_config_file(config_path):
    resolved_cfg = resolve_input_path(config_path)
    if resolved_cfg is None:
        raise ValueError("Config file '{}' not found".format(config_path))

    debug_log("Parsing config file: {}".format(resolved_cfg))
    config = BootConfig(resolved_cfg)

    with open(resolved_cfg, "r", encoding="utf-8") as cfg_file:
        for line_number, raw_line in enumerate(cfg_file, start=1):
            stripped = raw_line.strip()
            if not stripped or stripped.startswith("#"):
                continue

            try:
                tokens = shlex.split(stripped, comments=True)
            except ValueError as exc:
                raise ValueError("Invalid config syntax at {}:{}: {}".format(resolved_cfg, line_number, exc)) from exc

            for token in tokens:
                if "=" not in token:
                    raise ValueError("Invalid config token at {}:{}: '{}'".format(resolved_cfg, line_number, token))

                key, value = token.split("=", 1)
                if key == "--soc":
                    config.soc = value.lower()
                    debug_log("  --soc={}".format(config.soc))
                elif key in ("--bootloader", "--flash-writer"):
                    resolved = resolve_input_path(value, config.config_dir)
                    if resolved is None:
                        raise ValueError("Bootloader file '{}' not found ({}:{})".format(value, resolved_cfg, line_number))
                    config.bootloader = resolved
                    config.bootloader_display = value
                    debug_log("  --bootloader={}".format(config.bootloader))
                elif key == "--file":
                    resolved = resolve_input_path(value, config.config_dir)
                    if resolved is None:
                        raise ValueError("Application file '{}' not found ({}:{})".format(value, resolved_cfg, line_number))
                    config.files.append(resolved)
                    config.file_displays.append(value)
                    debug_log("  --file[{}]={}".format(len(config.files) - 1, resolved))
                elif key == "--interface":
                    config.interface = int(value, 0)
                    debug_log("  --interface={}".format(config.interface))
                elif key == "--alt-setting":
                    config.alt_setting = int(value, 0)
                    debug_log("  --alt-setting={}".format(config.alt_setting))
                elif key == "--transfer-size":
                    config.transfer_size = int(value, 0)
                    debug_log("  --transfer-size={}".format(config.transfer_size))
                else:
                    raise ValueError("Unsupported config token '{}' at {}:{}".format(key, resolved_cfg, line_number))

    if config.soc is None:
        raise ValueError("No --soc entry found in '{}'".format(resolved_cfg))

    if config.bootloader is None:
        raise ValueError("No --bootloader or --flash-writer entry found in '{}'".format(resolved_cfg))

    if (config.transfer_size % DFU_TRANSFER_SIZE_GRANULARITY != 0 or
            config.transfer_size > DFU_TRANSFER_SIZE_MAX or config.transfer_size < DFU_TRANSFER_SIZE_GRANULARITY):
        raise ValueError("Invalid transfer size {}. It should be a multiple of {} and <= {}".format(
            config.transfer_size,
            DFU_TRANSFER_SIZE_GRANULARITY,
            DFU_TRANSFER_SIZE_MAX,
        ))

    debug_log("Config parsed successfully: {} files loaded".format(len(config.files)))
    return config


def get_dfu_command(use_sdk_utility):
    if use_sdk_utility:
        executable = "dfu-util.exe" if os.name == "nt" else "dfu-util"
        dfu_cmd = os.path.join(SDK_DFU_UTILITY_DIR, executable)
        if not os.path.exists(dfu_cmd):
            raise ValueError("SDK dfu-util binary '{}' not found".format(dfu_cmd))
        return dfu_cmd

    return "dfu-util.exe" if os.name == "nt" else "dfu-util"


def get_dfu_list_output(dfu_cmd):
    result = subprocess.run([dfu_cmd, "-l"], capture_output=True, text=True)
    stdout = result.stdout or ""
    stderr = result.stderr or ""
    return result.returncode, (stdout + ("\n" if stdout and stderr else "") + stderr)


def wait_for_dfu_enumeration(dfu_cmd):
    deadline = time.time() + DFU_ENUMERATION_TIMEOUT_SEC
    waiting_message_printed = False
    while time.time() < deadline:
        _, output = get_dfu_list_output(dfu_cmd)
        # Accept any DFU device, even if it shows as UNKNOWN
        # Some bootloaders don't populate all USB string descriptors
        if "Found DFU:" in output:
            debug_log("DFU device detected")
            return
        if not waiting_message_printed:
            print("Waiting for DFU device to be enumerated ....")
            waiting_message_printed = True
        if VERBOSE:
            debug_log("dfu-util output: {}".format(output[:200]))
        time.sleep(DFU_ENUMERATION_POLL_INTERVAL_SEC)

    raise RuntimeError("Timed out waiting for DFU enumeration")


def wait_for_dfu_ready_after_object(dfu_cmd, timeout_sec):
    """Wait until dfu-util reports an idle DFU device, accepting one stable response."""
    deadline = time.time() + timeout_sec

    while time.time() < deadline:
        return_code, output = get_dfu_list_output(dfu_cmd)
        normalized = output.lower()

        if return_code == 0 and "found dfu:" in normalized:
            busy_markers = (
                "dfu_dnload_sync",
                "dfu_dnbusy",
                "dfu_manifest_sync",
                "dfu_manifest",
                "dnload-sync",
                "dnbusy",
                "manifest-sync",
                "manifest",
            )
            if not any(marker in normalized for marker in busy_markers):
                return True

        time.sleep(DFU_POST_OBJECT_POLL_INTERVAL_SEC)

    return False


ACTIVE_PROGRESS_BARS = set()


def register_progress_bar(bar):
    ACTIVE_PROGRESS_BARS.add(bar)
    return bar


def close_progress_bar(bar):
    if bar is not None:
        ACTIVE_PROGRESS_BARS.discard(bar)
        bar.close()


def finish_progress_bar(bar, file_size):
    if bar is None:
        return
    bar.n = file_size
    bar.refresh()
    close_progress_bar(bar)


def close_all_progress_bars():
    bars = list(ACTIVE_PROGRESS_BARS)
    ACTIVE_PROGRESS_BARS.clear()
    for bar in bars:
        bar.close()


def run_dfu_download(dfu_cmd, filename, interface, alt_setting, transfer_size, reset_req=False, allow_status_loss=False, show_progress=True, wait_for_idle_before_download=False):
    if not os.path.exists(filename):
        raise ValueError("File '{}' not found".format(filename))

    command = [
        dfu_cmd,
        "-a", str(alt_setting),
        "-i", str(interface),
        "-t", str(transfer_size),
    ]
    if reset_req:
        command.append("-R")
    command.extend(["-D", filename])

    if VERBOSE:
        print("----------------------------------------------------------------------------")
        print("Executing DFU command with alt_setting={} interface={} transfer_size={}".format(
            alt_setting,
            interface,
            transfer_size,
        ))
        print("DFU command: {}".format(" ".join(command)))
        print("----------------------------------------------------------------------------")

    file_size = os.path.getsize(filename)
    if show_progress:
        print("Sending {} ...".format(os.path.basename(filename)))
        bar = register_progress_bar(tqdm(
            total=file_size,
            unit="bytes",
            unit_scale=True,
            leave=False,
            desc="Transferring",
            bar_format="{desc}: {percentage:3.0f}%|{bar}| {n_fmt}/{total_fmt} [{elapsed}<{remaining}, {rate_fmt}]",
        ))
    else:
        bar = None

    total_elapsed = 0.0
    for attempt in range(1, DFU_TRANSIENT_RETRY_COUNT + 1):
        if wait_for_idle_before_download:
            if not wait_for_dfu_ready_after_object(dfu_cmd, DFU_POST_OBJECT_READY_TIMEOUT_SEC):
                close_progress_bar(bar)
                raise RuntimeError("Timed out waiting for DFU device to become idle for '{}'".format(filename))
        else:
            wait_for_dfu_enumeration(dfu_cmd)

        start_time = time.time()
        try:
            # For final transfer, use shorter timeout since device may boot and disconnect
            timeout = DFU_FINAL_TRANSFER_TIMEOUT_SEC if allow_status_loss else None
            result = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
        except subprocess.TimeoutExpired:
            # Expected for final transfer - device booted and disconnected
            if allow_status_loss:
                close_progress_bar(bar)
                debug_log("DFU command timed out after final transfer (expected - device booted)", level="INFO")
                return round(time.time() - start_time, 2)
            close_progress_bar(bar)
            raise RuntimeError("DFU transfer timed out for '{}'".format(filename))
        except Exception:
            close_progress_bar(bar)
            raise
        elapsed = round(time.time() - start_time, 2)
        total_elapsed += elapsed

        combined_output = "{}\n{}".format(result.stdout or "", result.stderr or "").lower()

        for marker in DFU_FATAL_OUTPUT_MARKERS:
            if marker in combined_output:
                close_progress_bar(bar)
                raise RuntimeError(
                    "DFU transfer did not reach a clean completion for '{}': '{}'".format(filename, marker)
                )

        if result.returncode == 0:
            for marker in DFU_TRANSIENT_STATUS_MARKERS:
                if marker in combined_output:
                    if allow_status_loss:
                        if bar is not None:
                            finish_progress_bar(bar, file_size)
                        debug_log(
                            "DFU status read was unavailable after final transfer completion; treating transfer as successful.",
                            level="WARN",
                        )
                        return round(total_elapsed, 2)

                    debug_log(
                        "DFU status read was not available after transfer (attempt {}): '{}'".format(attempt, marker),
                        level="WARN",
                    )

                    deadline = time.time() + DFU_POST_OBJECT_READY_TIMEOUT_SEC
                    while time.time() < deadline:
                        _, device_output = get_dfu_list_output(dfu_cmd)
                        if "Found DFU:" not in device_output:
                            debug_log("Waiting for DFU device after unavailable manifest status...")
                        else:
                            debug_log("DFU device is visible, but manifest status still could not be confirmed; waiting...")
                        time.sleep(DFU_POST_OBJECT_POLL_INTERVAL_SEC)

                    close_progress_bar(bar)
                    raise RuntimeError(
                        "DFU manifest status was not confirmed for '{}'; next object was not sent".format(filename)
                    )

            if bar is not None:
                finish_progress_bar(bar, file_size)
            debug_log(
                "DFU object download and manifest status completed in {}s".format(round(total_elapsed, 2)),
                level="DEBUG",
            )
            return round(total_elapsed, 2)

        retryable = False
        for marker in DFU_TRANSIENT_RETRYABLE_MARKERS:
            if marker in combined_output:
                retryable = True
                break

        if retryable and attempt < DFU_TRANSIENT_RETRY_COUNT:
            debug_log(
                "Transient DFU error on attempt {} for '{}'. Waiting {:.1f}s before retry...".format(
                    attempt, filename, DFU_RETRY_DELAY_SEC
                ),
                level="WARN",
            )
            if not wait_for_dfu_ready_after_object(dfu_cmd, DFU_POST_OBJECT_READY_TIMEOUT_SEC):
                close_progress_bar(bar)
                raise RuntimeError("Timed out waiting for DFU device to become idle after retry")
            continue

        close_progress_bar(bar)
        raise RuntimeError("DFU transfer failed for '{}'".format(filename))

    close_progress_bar(bar)
    raise RuntimeError("DFU transfer failed for '{}'".format(filename))


def parse_uart_response(filename):
    with open(filename, "rb") as response_file:
        response_bytes = response_file.read(128)

    response = int.from_bytes(response_bytes[0:4], "little")
    if response == BOOTLOADER_UNIFLASH_STATUS_LOAD_SUCCESS:
        return "[STATUS] Application load SUCCESS !!!"
    if response == BOOTLOADER_UNIFLASH_STATUS_LOAD_FAIL:
        return "[STATUS] ERROR: Application load FAILED !!!"
    if response == BOOTLOADER_UNIFLASH_STATUS_APPIMAGE_SIZE_EXCEEDED:
        return "[STATUS] ERROR: Application load FAILED, file size exceeds LIMIT on the EVM !!!"
    return "[STATUS] ERROR: Bad response from EVM !!!"


def xmodem_send_receive_file(filename, serial_port, baudrate=115200, get_response=True):
    if serial_port is None:
        raise ValueError("Serial port is required for UART bootstrap")
    if not os.path.exists(filename):
        raise ValueError("File '{}' not found".format(filename))

    debug_log("XMODEM transfer starting: file={} port={} baudrate={}".format(filename, serial_port, baudrate))
    try:
        ser = serial.Serial(port=serial_port, baudrate=baudrate, timeout=60)
        debug_log("Serial port opened successfully")
    except serial.serialutil.SerialException as exc:
        raise ValueError("Serial port '{}' not found or not accessible".format(serial_port)) from exc

    stream = open(filename, "rb")
    bar = register_progress_bar(tqdm(total=os.path.getsize(filename), unit="bytes", leave=False, desc="Sending {}".format(os.path.basename(filename))))

    def getc(size, timeout=1):
        return ser.read(size) or None

    def putc(data, timeout=1):
        bar.update(len(data))
        bar.refresh()
        return ser.write(data)

    modem = XMODEM1k(getc, putc)
    start_time = time.time()
    try:
        status = modem.send(stream, quiet=True, timeout=10, retry=10)
    except Exception:
        stream.close()
        close_progress_bar(bar)
        ser.close()
        raise
    elapsed = round(time.time() - start_time, 2)
    stream.close()

    if status is False:
        ser.close()
        close_progress_bar(bar)
        raise RuntimeError("XMODEM send failed for '{}'".format(filename))

    debug_log("XMODEM send completed in {}s".format(elapsed))

    response_status = None
    if get_response:
        debug_log("Waiting for XMODEM response...")
        response_filename = tempfile.NamedTemporaryFile(prefix="usb_boot_uart_resp_", suffix=".bin", delete=False).name
        try:
            with open(response_filename, "wb") as response_file:
                response_status_raw = modem.recv(response_file, quiet=True, timeout=20)
            if response_status_raw is None:
                close_progress_bar(bar)
                ser.close()
                raise RuntimeError("XMODEM receive failed for '{}'".format(filename))
            response_status = parse_uart_response(response_filename)
            debug_log("UART response: {}".format(response_status))
        finally:
            if os.path.exists(response_filename):
                os.remove(response_filename)

    ser.close()
    finish_progress_bar(bar, os.path.getsize(filename))
    debug_log("XMODEM transfer completed in {}s".format(elapsed))
    return response_status, elapsed


def resolve_bootstrap_transport(serial_port_provided):
    """Select bootstrap transport from the presence of a serial port."""
    if serial_port_provided:
        return "uart"
    return "dfu"


def get_x509_cert_len(prefix_bytes):
    if len(prefix_bytes) < 4 or prefix_bytes[0] != 0x30:
        return 0

    cert_len = prefix_bytes[1]
    if cert_len > 0x80 and cert_len != 0x82:
        return 0

    if cert_len == 0x82:
        cert_len = prefix_bytes[3] | (prefix_bytes[2] << 8)
        cert_len += 3
    else:
        cert_len += 1

    return cert_len + 1


def is_encrypted_mcelf(cert_bytes):
    return ENCRYPTION_OID in cert_bytes


def parse_note_segment_map(note_bytes):
    index = 0
    note_segment_map = None
    align_size = 4

    while index + 12 <= len(note_bytes):
        namesz, descsz, note_type = struct.unpack_from("<III", note_bytes, index)
        index += 12
        name_end = index + namesz
        desc_start = name_end + ((align_size - (namesz % align_size)) % align_size)
        desc_end = desc_start + descsz
        if desc_end > len(note_bytes):
            break

        if note_type == SEGMENT_MAP_NOTE_TYPE:
            note_segment_map = note_bytes[desc_start:desc_end]
            break

        index = desc_end + ((align_size - (descsz % align_size)) % align_size)

    return note_segment_map


def parse_mcelf(file_path):
    debug_log("Parsing MCELF from: {}".format(file_path))
    with open(file_path, "rb") as image_file:
        file_bytes = image_file.read()

    cert_len = get_x509_cert_len(file_bytes[:4])
    if cert_len == 0:
        raise ValueError("'{}' does not start with a valid X.509 certificate".format(file_path))
    debug_log("  X.509 certificate length: {} bytes".format(cert_len))

    elf_start = cert_len
    if file_bytes[elf_start:elf_start + 4] != b"\x7fELF":
        raise ValueError("'{}' does not contain a valid ELF after the X.509 certificate".format(file_path))

    elf_class = file_bytes[elf_start + 4]
    elf_endian = file_bytes[elf_start + 5]  # 1=little, 2=big
    
    # First, determine the ELF header size from the file itself
    # e_ehsize field location is class-dependent but at a known offset:
    # - ELF32: e_ehsize @ offset 40-41
    # - ELF64: e_ehsize @ offset 48-49
    # Read enough bytes to reach both possible locations
    preliminary_header = file_bytes[elf_start:elf_start + 50]
    
    if elf_class == ELFCLASS_32:
        elf_class_str = "ELF32"
        elf_header_size = 52
        ehsize_offset = 40
    elif elf_class == ELFCLASS_64:
        elf_class_str = "ELF64"
        elf_header_size = 64
        ehsize_offset = 52
    else:
        raise ValueError("'{}' has unsupported ELF class {}".format(file_path, elf_class))

    if elf_start + elf_header_size > len(file_bytes):
        raise ValueError("'{}' has a truncated ELF header".format(file_path))

    header_bytes = file_bytes[elf_start:elf_start + elf_header_size]
    debug_log("  ELF class: {} (header size: {} bytes)".format(elf_class_str, elf_header_size))

    # Parse all header fields by their byte offsets (per ELF specification)
    e_version = struct.unpack("<I", header_bytes[20:24])[0]           # offset 20-23
    e_ehsize = struct.unpack("<H", header_bytes[ehsize_offset:ehsize_offset+2])[0]

    if e_ehsize != elf_header_size:
        raise ValueError("'{}' has inconsistent ELF e_ehsize={} (expected {})".format(
            file_path, e_ehsize, elf_header_size
        ))
    
    if elf_class == ELFCLASS_32:
        e_phoff = struct.unpack("<I", header_bytes[28:32])[0]         # offset 28-31
        e_phentsize = struct.unpack("<H", header_bytes[42:44])[0]     # offset 42-43
        e_phnum = struct.unpack("<H", header_bytes[44:46])[0]         # offset 44-45
    else:  # ELF64
        e_phoff = struct.unpack("<Q", header_bytes[32:40])[0]         # offset 32-39
        e_phentsize = struct.unpack("<H", header_bytes[54:56])[0]     # offset 54-55
        e_phnum = struct.unpack("<H", header_bytes[56:58])[0]         # offset 56-57
    
    debug_log("  ELF version: 0x{:08x}".format(e_version))
    debug_log("  Program header offset: {}".format(e_phoff))
    debug_log("  Program header entry size: {}".format(e_phentsize))
    debug_log("  Program header count: {}".format(e_phnum))

    if e_phnum > 32:
        raise ValueError("'{}' has {} program headers, but the current DFU target only supports 32 or fewer".format(file_path, e_phnum))

    # Define program header format strings based on ELF class (derived from spec)
    if elf_class == ELFCLASS_32:
        # ELF32 program header (8 x 4-byte fields):
        # p_type(0) p_offset(1) p_vaddr(2) p_paddr(3) p_filesz(4) p_memsz(5) p_flags(6) p_align(7)
        ph_format = "<IIIIIIII"
        ph_type_idx, ph_offset_idx, ph_vaddr_idx, ph_paddr_idx, ph_filesz_idx = 0, 1, 2, 3, 4
    else:  # ELF64
        # ELF64 program header (mixed field sizes):
        # p_type(0:I) p_flags(1:I) p_offset(2:Q) p_vaddr(3:Q) p_paddr(4:Q) p_filesz(5:Q) p_memsz(6:Q) p_align(7:Q)
        ph_format = "<IIQQQQQQ"
        ph_type_idx, ph_offset_idx, ph_vaddr_idx, ph_paddr_idx, ph_filesz_idx = 0, 2, 3, 4, 5
    
    program_headers = []
    for index in range(e_phnum):
        ph_offset = elf_start + e_phoff + (index * e_phentsize)
        ph_bytes = file_bytes[ph_offset:ph_offset + e_phentsize]
        
        # Unpack entire program header using format derived from ELF specification
        ph_tuple = struct.unpack(ph_format, ph_bytes[:struct.calcsize(ph_format)])
        
        program_headers.append({
            "index": index,
            "type": ph_tuple[ph_type_idx],
            "offset": int(ph_tuple[ph_offset_idx]),
            "vaddr": int(ph_tuple[ph_vaddr_idx]),
            "paddr": int(ph_tuple[ph_paddr_idx]),
            "filesz": int(ph_tuple[ph_filesz_idx]),
        })

    if not program_headers or program_headers[0]["type"] != PT_NOTE:
        raise ValueError("'{}' does not contain the expected note segment as program header 0".format(file_path))

    debug_log("  Program header[0] is PT_NOTE segment")

    note_header = program_headers[0]
    note_segment_end = note_header["offset"] + note_header["filesz"]

    # Send first 4KB blindly as metadata object (or entire file if smaller)
    # Device parser will extract headers/note and ignore any segment data
    METADATA_BUFFER_SIZE = 4096
    metadata_end = min(METADATA_BUFFER_SIZE, len(file_bytes))
    metadata_payload = file_bytes[:metadata_end]

    if len(metadata_payload) > DFU_MAX_OBJECT_PAYLOAD:
        raise ValueError(
            "Metadata object for '{}' is {} bytes, which exceeds the DFU payload limit of {} bytes".format(
                file_path,
                len(metadata_payload),
                DFU_MAX_OBJECT_PAYLOAD,
            )
        )

    debug_log("  Metadata payload size: {} bytes (first 4KB of file, limit: {} bytes)".format(
        len(metadata_payload), DFU_MAX_OBJECT_PAYLOAD))

    note_bytes = file_bytes[elf_start + note_header["offset"]: elf_start + note_segment_end]
    note_segment_map = parse_note_segment_map(note_bytes)
    encrypted = is_encrypted_mcelf(file_bytes[:cert_len])

    debug_log("  Image encryption: {}".format("YES" if encrypted else "NO"))

    segments = []
    for header_entry in program_headers:
        if header_entry["type"] != PT_LOAD or header_entry["filesz"] == 0:
            continue

        extra_auth_bytes = 32 if encrypted and header_entry["index"] == (e_phnum - 1) else 0
        payload_start = cert_len + header_entry["offset"]
        payload_end = payload_start + header_entry["filesz"] + extra_auth_bytes
        payload = file_bytes[payload_start:payload_end]
        if len(payload) != (header_entry["filesz"] + extra_auth_bytes):
            raise ValueError("Segment {} payload for '{}' could not be extracted fully".format(header_entry["index"], file_path))

        core_id = 0
        if note_segment_map is not None and header_entry["index"] > 0:
            map_index = header_entry["index"] - 1
            if map_index < len(note_segment_map):
                core_id = note_segment_map[map_index]

        segments.append({
            "segment_id": header_entry["index"],
            "core_id": core_id,
            "load_addr": header_entry["vaddr"],
            "payload": payload,
        })

        debug_log("  Segment[{}]: vaddr=0x{:08x} size={} bytes (+=32 auth) core_id={}".format(
            header_entry["index"], header_entry["vaddr"], len(payload) - extra_auth_bytes, core_id))

    if not segments:
        raise ValueError("'{}' does not contain any PT_LOAD segments with file data".format(file_path))

    debug_log("Total segments extracted: {}".format(len(segments)))

    return {
        "file_path": file_path,
        "cert_len": cert_len,
        "elf_class": elf_class,
        "elf_version": e_version,
        "metadata_payload": metadata_payload,
        "segments": segments,
    }


def pack_sbl_dfu_header(msg_type, session_id, segment_id=0, segment_size=0, image_id=0, core_id=0, load_addr=0, args=0):
    header_bytes = struct.pack(
        "<I I I I I I I I I",
        SBL_DFU_MAGIC,
        msg_type,
        session_id,
        segment_id,
        segment_size,
        image_id,
        core_id,
        load_addr,
        args,
    )
    
    msg_type_str = {
        SBL_DFU_MSG_METADATA: "METADATA",
        SBL_DFU_MSG_SEGMENT: "SEGMENT",
        SBL_DFU_MSG_IMG_TRANSFER_DONE: "IMG_TRANSFER_DONE",
        SBL_DFU_MSG_TRANSFER_COMPLETED: "TRANSFER_COMPLETED",
    }.get(msg_type, "UNKNOWN")
    
    debug_log("DFU Header: magic=0x{:08x} type={} session_id=0x{:08x} seg_id={} seg_size={} img_id={} core_id={} load_addr=0x{:08x} args={}".format(
        SBL_DFU_MAGIC, msg_type_str, session_id, segment_id, segment_size, image_id, core_id, load_addr, args))
    
    return header_bytes


def send_dfu_object(dfu_cmd, interface, alt_setting, transfer_size, header_bytes, payload_bytes, description):
    with tempfile.NamedTemporaryFile(prefix="usb_bootloader_", suffix=".bin", delete=False) as object_file:
        object_file.write(header_bytes)
        object_file.write(payload_bytes)
        object_path = object_file.name

    try:
        total_size = len(header_bytes) + len(payload_bytes)

        debug_log("Sending DFU object: {} (header={} payload={} total={} bytes)".format(
            description, len(header_bytes), len(payload_bytes), total_size))

        allow_status_loss = False
        skip_wait_before = False
        if len(header_bytes) >= 8:
            msg_type = struct.unpack_from("<I", header_bytes, 4)[0]
            allow_status_loss = (msg_type == SBL_DFU_MSG_TRANSFER_COMPLETED)
            # For final message, device will boot and disconnect - skip pre-wait
            skip_wait_before = (msg_type == SBL_DFU_MSG_TRANSFER_COMPLETED)

        elapsed = run_dfu_download(
            dfu_cmd,
            object_path,
            interface,
            alt_setting,
            transfer_size,
            allow_status_loss=allow_status_loss,
            show_progress=False,
            wait_for_idle_before_download=(not skip_wait_before),
        )
    finally:
        if os.path.exists(object_path):
            os.remove(object_path)

    return elapsed


def is_mcelf_image(file_path):
    """Return True when an application image is in MCELF format."""
    if file_path.lower().endswith(".mcelf"):
        return True

    with open(file_path, "rb") as image_file:
        prefix = image_file.read(4096)

    cert_len = get_x509_cert_len(prefix[:4])
    if cert_len == 0 or cert_len + 4 > len(prefix):
        return False

    return prefix[cert_len:cert_len + 4] == b"\x7fELF"


def resolve_transfer_mode(file_paths):
    """Determine transfer mode from application image format."""
    if not file_paths:
        return "none"

    mcelf_flags = [is_mcelf_image(file_path) for file_path in file_paths]
    if any(mcelf_flags) and not all(mcelf_flags):
        raise ValueError("Mixed MCELF and non-MCELF application images are not supported")

    return "fragmented" if all(mcelf_flags) else "whole"


def send_fragmented_images(config, dfu_cmd, session_id):
    total_images = len(config.files)
    debug_log("Starting fragmented transfer mode: {} images, session_id=0x{:08x}".format(total_images, session_id))
    
    for image_id, file_path in enumerate(config.files):
        image_name = os.path.basename(file_path)
        image_display = config.file_displays[image_id] if image_id < len(config.file_displays) else image_name
        print("Executing command {} of {} ...".format(image_id + 2, len(config.files) + 1))
        image_size = os.path.getsize(file_path)
        print("Sending {} ...".format(image_display))
        image_bar = register_progress_bar(tqdm(
            total=image_size,
            unit="bytes",
            unit_scale=True,
            leave=False,
            desc="Transferring",
            bar_format="{desc}: {percentage:3.0f}%|{bar}| {n_fmt}/{total_fmt} [{elapsed}<{remaining}, {rate_fmt}]",
        ))
        image_start = time.time()

        mcelf = parse_mcelf(file_path)

        metadata_header = pack_sbl_dfu_header(
            SBL_DFU_MSG_METADATA,
            session_id,
            segment_id=0,
            segment_size=len(mcelf["metadata_payload"]),
            image_id=image_id,
        )
        send_dfu_object(
            dfu_cmd,
            config.interface,
            config.alt_setting,
            config.transfer_size,
            metadata_header,
            mcelf["metadata_payload"],
            "metadata for image {} ({})".format(image_id, os.path.basename(file_path)),
        )
        remaining_bytes = max(0, image_size - image_bar.n)
        image_bar.update(min(len(mcelf["metadata_payload"]), remaining_bytes))

        for segment in mcelf["segments"]:
            debug_log("  Sending segment[{}] from image[{}]: vaddr=0x{:08x} size={} bytes".format(
                segment["segment_id"], image_id, segment["load_addr"], len(segment["payload"])))
            
            segment_header = pack_sbl_dfu_header(
                SBL_DFU_MSG_SEGMENT,
                session_id,
                segment_id=segment["segment_id"],
                segment_size=len(segment["payload"]),
                image_id=image_id,
                core_id=segment["core_id"],
                load_addr=segment["load_addr"],
            )
            send_dfu_object(
                dfu_cmd,
                config.interface,
                config.alt_setting,
                config.transfer_size,
                segment_header,
                segment["payload"],
                "segment {} for image {} ({})".format(segment["segment_id"], image_id, os.path.basename(file_path)),
            )

            # Advance only the one progress bar for the current image.
            # The remaining bytes are completed by finish_progress_bar().
            segment_bytes = len(segment["payload"])
            remaining_bytes = max(0, image_size - image_bar.n)
            image_bar.update(min(segment_bytes, remaining_bytes))

        debug_log("  Sending IMG_TRANSFER_DONE for image[{}]".format(image_id))
        image_done_header = pack_sbl_dfu_header(
            SBL_DFU_MSG_IMG_TRANSFER_DONE,
            session_id,
            image_id=image_id,
        )
        send_dfu_object(
            dfu_cmd,
            config.interface,
            config.alt_setting,
            config.transfer_size,
            image_done_header,
            b"",
            "image completion marker for image {} ({})".format(image_id, image_name),
        )

        finish_progress_bar(image_bar, image_size)
        elapsed = round(time.time() - image_start, 2)
        print("Sent {} of size {} bytes in {}s.".format(image_display, image_size, elapsed))

    debug_log("Sending TRANSFER_COMPLETED: total_images={}".format(total_images))
    transfer_done_header = pack_sbl_dfu_header(
        SBL_DFU_MSG_TRANSFER_COMPLETED,
        session_id,
        args=total_images,
    )
    send_dfu_object(
        dfu_cmd,
        config.interface,
        config.alt_setting,
        config.transfer_size,
        transfer_done_header,
        b"",
        "transfer completion marker",
    )


def send_whole_images(config, dfu_cmd):
    for image_id, file_path in enumerate(config.files):
        image_name = os.path.basename(file_path)
        image_display = config.file_displays[image_id] if image_id < len(config.file_displays) else image_name
        print("Executing command {} of {} ...".format(image_id + 2, len(config.files) + 1))
        print("Sending {} ...".format(image_display))
        elapsed = run_dfu_download(
            dfu_cmd,
            file_path,
            config.interface,
            config.alt_setting,
            config.transfer_size,
        )
        print("Sent {} of size {} bytes in {}s.".format(
            image_display, os.path.getsize(file_path), elapsed))


def main():
    global VERBOSE

    args = parse_cli_args()
    VERBOSE = args.verbose
    print("")
    print("Parsing config file ...")
    config = parse_config_file(args.cfg)
    dfu_cmd = get_dfu_command(args.use_sdk_utility)
    print("Parsing config file ... SUCCESS. Found {} command(s) !!!".format(len(config.files) + 1))
    print("")

    # Determine bootstrap method based on serial port parameter
    bootstrap_transport = resolve_bootstrap_transport(args.serial_port is not None)

    if VERBOSE:
        debug_log("Using config '{}'".format(config.config_path))
        debug_log("Detected device: '{}'".format(config.soc))
        debug_log("Bootstrap transport: {}".format(bootstrap_transport))
        debug_log("DFU utility: {}".format(dfu_cmd))

        debug_log("Bootstrap arguments:")
        debug_log("  Bootloader: {}".format(config.bootloader))
        debug_log("  DFU interface: {}".format(config.interface))
        debug_log("  DFU alt_setting: {}".format(config.alt_setting))
        debug_log("  ROM DFU transfer_size: {}".format(ROM_DFU_TRANSFER_SIZE))
        debug_log("  SBL DFU transfer_size: {}".format(config.transfer_size))

    if bootstrap_transport == "uart":
        # UART bootstrap: Send bootloader via XMODEM
        if args.serial_port is None:
            raise ValueError(
                "Serial port must be provided with -p/--serial-port for UART bootstrap.\n"
                "Example: --serial-port /dev/ttyUSB0"
            )
        print("Executing command 1 of {} ...".format(len(config.files) + 1))
        print("Found SBL DFU bootloader ... sending {}".format(
            config.bootloader_display or os.path.basename(config.bootloader)))
        debug_log("UART serial port: {}".format(args.serial_port))
        debug_log("Bootloader will load via XMODEM, then accept USB DFU for applications")
        _, elapsed = xmodem_send_receive_file(config.bootloader, args.serial_port, get_response=False)
    else:
        # ROM DFU bootstrap: Send bootloader via ROM DFU
        if args.serial_port is not None:
            debug_log("Serial port '{}' supplied but not used - ROM DFU bootstrap selected".format(args.serial_port))
        print("Executing command 1 of {} ...".format(len(config.files) + 1))
        print("Found SBL DFU bootloader ... sending {}".format(
            config.bootloader_display or os.path.basename(config.bootloader)))
        debug_log("ROM will load bootloader via DFU, then bootloader accepts USB DFU for applications")
        elapsed = run_dfu_download(
            dfu_cmd,
            config.bootloader,
            config.interface,
            config.alt_setting,
            ROM_DFU_TRANSFER_SIZE,
            allow_status_loss=True,
        )

    print("Sent bootloader {} of size {} bytes in {}s.".format(
        config.bootloader_display, os.path.getsize(config.bootloader), elapsed))

    if VERBOSE:
        print("Waiting {}s for the bootloader to come up before continuing...".format(BOOTLOADER_BOOT_UP_SETTLE_DELAY_SEC))
    time.sleep(BOOTLOADER_BOOT_UP_SETTLE_DELAY_SEC)

    if not config.files:
        debug_log("No application files listed in the config. Bootstrap stage only.")
        return

    session_id = args.session_id if args.session_id is not None else int(time.time()) & 0xFFFFFFFF
    debug_log("Generated session_id=0x{:08x}".format(session_id))

    transfer_mode = resolve_transfer_mode(config.files)
    if transfer_mode == "fragmented":
        debug_log("Using fragmented transfer mode (object-based DFU protocol)")
        send_fragmented_images(config, dfu_cmd, session_id)
    else:
        debug_log("Using whole-image transfer mode (direct file send)")
        send_whole_images(config, dfu_cmd)


if __name__ == "__main__":
    try:
        main()
    except BaseException as exc:
        close_all_progress_bars()
        print("[ERROR] {}".format(exc))
        sys.exit(1)