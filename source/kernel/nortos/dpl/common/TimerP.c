/*
 *  Copyright (C) 2018-2026 Texas Instruments Incorporated
 *
 *  Redistribution and use in source and binary forms, with or without
 *  modification, are permitted provided that the following conditions
 *  are met:
 *
 *    Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 *    Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the
 *    distribution.
 *
 *    Neither the name of Texas Instruments Incorporated nor the names of
 *    its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 *  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 *  "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 *  LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 *  A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 *  OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 *  SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 *  LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 *  DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 *  THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 *  (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 *  OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <kernel/dpl/TimerP.h>
#include <kernel/dpl/CacheP.h>
#include <kernel/dpl/AddrTranslateP.h>
#include <stdbool.h>
#include <stddef.h>

#include <drivers/hw_include/cslr_soc.h>

/* GP timer implementation for clock tick */

#define TIMER_IRQ_EOI           (0x20u)
#define TIMER_IRQ_STATUS_RAW    (0x24u)
#define TIMER_IRQ_STATUS        (0x28u)
#define TIMER_IRQ_INT_ENABLE    (0x2Cu)
#define TIMER_IRQ_INT_DISABLE   (0x30u)
#define TIMER_TCLR              (0x38u)
#define TIMER_TCRR              (0x3cu)
#define TIMER_TLDR              (0x40u)
#define TIMER_TWPS              (0x48u)
#define TIMER_TCLR_PEND_SHIFT   (0U)
#define TIMER_TCRR_PEND_SHIFT   (1U)
#define TIMER_TLDR_PEND_SHIFT   (2U)
#define TIMER_TCLR_PEND_MASK    (1U << TIMER_TCLR_PEND_SHIFT)
#define TIMER_TCRR_PEND_MASK    (1U << TIMER_TCRR_PEND_SHIFT)
#define TIMER_TLDR_PEND_MASK    (1U << TIMER_TLDR_PEND_SHIFT)

#define TIMER_OVF_INT_SHIFT     (0x1)

#ifdef ENABLE_DPL_TIMER_FAULT_INJECTION
    /* Fault handler for injecting fault for DPL Timer */
    extern void TestDplTimer_faultInjectStubHandler(uint32_t *xsferStatus);
#endif

/* Valid timer peripheral base addresses for the SOC being built */
static const uint32_t TimerP_validBaseAddr[] =
{
#if defined(SOC_AM275X)
    CSL_TIMER0_CFG_BASE,  CSL_TIMER1_CFG_BASE,
    CSL_TIMER2_CFG_BASE,  CSL_TIMER3_CFG_BASE,
    CSL_TIMER4_CFG_BASE,  CSL_TIMER5_CFG_BASE,
    CSL_TIMER6_CFG_BASE,  CSL_TIMER7_CFG_BASE,
    CSL_TIMER8_CFG_BASE,  CSL_TIMER9_CFG_BASE,
    CSL_TIMER10_CFG_BASE, CSL_TIMER11_CFG_BASE,
    CSL_TIMER12_CFG_BASE, CSL_TIMER13_CFG_BASE,
    CSL_TIMER14_CFG_BASE, CSL_TIMER15_CFG_BASE,
    CSL_WKUP_TIMER0_CFG_BASE, CSL_WKUP_TIMER1_CFG_BASE,
#elif defined(SOC_AM62AX) || defined(SOC_AM62DX) || defined(SOC_AM62PX) || \
      defined(SOC_AM62X)  || defined(SOC_J722S)
    CSL_TIMER0_CFG_BASE, CSL_TIMER1_CFG_BASE,
    CSL_TIMER2_CFG_BASE, CSL_TIMER3_CFG_BASE,
    CSL_TIMER4_CFG_BASE, CSL_TIMER5_CFG_BASE,
    CSL_TIMER6_CFG_BASE, CSL_TIMER7_CFG_BASE,
    CSL_MCU_TIMER0_CFG_BASE, CSL_MCU_TIMER1_CFG_BASE,
    CSL_MCU_TIMER2_CFG_BASE, CSL_MCU_TIMER3_CFG_BASE,
    CSL_WKUP_TIMER0_CFG_BASE, CSL_WKUP_TIMER1_CFG_BASE,
#elif defined(SOC_AM62LX)
    CSL_TIMER0_CFG_BASE, CSL_TIMER1_CFG_BASE,
    CSL_TIMER2_CFG_BASE, CSL_TIMER3_CFG_BASE,
    CSL_WKUP_TIMER0_CFG_BASE, CSL_WKUP_TIMER1_CFG_BASE,
#else
#error "TimerP: valid timer base addresses not defined for this SOC"
#endif
};

static bool TimerP_isValidBaseAddr(uint32_t baseAddr)
{
    uint32_t instance;
    uint32_t loopCount;
    bool isValid = false;

    loopCount = (sizeof(TimerP_validBaseAddr) /
                 sizeof(TimerP_validBaseAddr[0]));

    for(instance = 0U; instance < loopCount; instance++)
    {
        /* baseAddr is the local address of the timer. On cores that use address
         * translation (e.g. M4F: 0x04800000 -> 0x84800000) it differs from the
         * system address; otherwise AddrTranslateP_getLocalAddr() returns the
         * system address unchanged */
        if((uint32_t)(uintptr_t)AddrTranslateP_getLocalAddr(TimerP_validBaseAddr[instance]) == baseAddr)
        {
            isValid = true;
            break;
        }
    }

    return isValid;
}

void TimerP_Params_init(TimerP_Params *params)
{
    params->inputPreScaler = 1;
    params->inputClkHz = 25*1000000;
    params->periodInUsec = 1000;
    params->periodInNsec = 0; /* periodInUsec is used when periodInNsec is 0 */
    params->oneshotMode = 0;
    params->enableOverflowInt = 1;
    params->enableDmaTrigger = 0; /* NOT USED */
}

int32_t TimerP_setup(uint32_t baseAddr, TimerP_Params *params)
{
    volatile uint32_t *addr;

    /* TIMER_TWPS register to wait if previous write operation is in
     * pending state before writing to timer registers
    -* check if write operation is complete by checking the
     * pending status bits of the TIMER_TWPS register
     */
    volatile uint32_t *twps_addr;
    uint32_t ctrlVal;
    uint32_t countVal, reloadVal;
    uint64_t timeInNsec, inputClkHz, timerCycles;
    int32_t  status = SystemP_SUCCESS;

    if((TimerP_isValidBaseAddr(baseAddr) == false) || (params == NULL))
    {
        DebugP_logError("TimerP_setup: invalid baseAddr or NULL params\r\n");
        status = SystemP_FAILURE;
    }
    else if((params->inputPreScaler == 0U) || (params->inputClkHz == 0U) ||
            ((params->periodInUsec == 0U) && (params->periodInNsec == 0U)) ||
            (params->inputPreScaler > 256U) ||
            ((params->inputClkHz % params->inputPreScaler) != 0U))
    {
        DebugP_logError("TimerP_setup: invalid params\r\n");
        status = SystemP_FAILURE;
    }
    else
    {
        /* stop timer and clear pending interrupts */
        TimerP_stop(baseAddr);
        TimerP_clearOverflowInt(baseAddr);

        timeInNsec = (uint64_t)params->periodInNsec;
        if(timeInNsec == 0U)
        {
            timeInNsec = params->periodInUsec*1000U;
        }

        inputClkHz = params->inputClkHz / params->inputPreScaler;
        timerCycles =  ( inputClkHz * timeInNsec ) / 1000000000U;

        /* if timerCycles > 32b then we cannot give accurate timing */
        if(timerCycles >= 0xFFFFFFFFU)
        {
            DebugP_logError("TimerP_setup: period too large for timer resolution\r\n");
            status = SystemP_FAILURE;
        }
        else
        {
            /* calculate count and reload value register value */
            countVal = 0xFFFFFFFFu - (uint32_t)timerCycles - 1U;

            /* keep reload value as 0, later if auto-reload is enabled it will be set */
            reloadVal = 0;

            /* calculate control register value, keep timer disabled */
            ctrlVal = 0;
            if(params->inputPreScaler > 1U)
            {
                uint32_t preScaleVal;

                for(preScaleVal=8; preScaleVal>=1U; preScaleVal--)
                {
                    if( (params->inputPreScaler & (0x1U << preScaleVal)) != 0U )
                    {
                        break;
                    }
                }

                /* enable pre-scaler */
                ctrlVal |= (0x1U << 5);
                /* set pre-scaler value */
                ctrlVal |= ( ((preScaleVal - 1U) & 0x7U) << 2);
            }
            if(params->oneshotMode == 0U)
            {
                /* autoreload timer */
                ctrlVal |= (0x1U << 1);
                reloadVal = countVal;
            }
            twps_addr = (volatile uint32_t *)(baseAddr + TIMER_TWPS);
            /* set timer control value */
            addr = (volatile uint32_t *)(baseAddr + TIMER_TCLR);
            while((*twps_addr & TIMER_TCLR_PEND_MASK) == TIMER_TCLR_PEND_MASK)
            {}

            *addr = ctrlVal;

            while((*twps_addr & TIMER_TCLR_PEND_MASK) == TIMER_TCLR_PEND_MASK)
            {}

            /* set timer count value */
            addr = (volatile uint32_t *)(baseAddr + TIMER_TCRR);
            while((*twps_addr & TIMER_TCRR_PEND_MASK) == TIMER_TCRR_PEND_MASK)
            {}

            *addr = countVal;
            while((*twps_addr & TIMER_TCRR_PEND_MASK) == TIMER_TCRR_PEND_MASK)
            {}

            /* set reload value */
            addr = (volatile uint32_t *)(baseAddr + TIMER_TLDR);
            while((*twps_addr & TIMER_TLDR_PEND_MASK) == TIMER_TLDR_PEND_MASK)
            {}
            *addr = reloadVal;

            while((*twps_addr & TIMER_TLDR_PEND_MASK) == TIMER_TLDR_PEND_MASK)
            {}

            /* enable/disable interrupts */
            if((bool)params->enableOverflowInt == true)
            {
                /* enable interrupt */
                addr = (volatile uint32_t *)(baseAddr + TIMER_IRQ_INT_ENABLE);
                *addr = (0x1U << TIMER_OVF_INT_SHIFT);
            }
            else
            {
                /* disable interrupt */
                addr = (volatile uint32_t *)(baseAddr + TIMER_IRQ_INT_DISABLE);
                *addr = (0x1U << TIMER_OVF_INT_SHIFT);
            }
        }
    }

    return status;
}

int32_t TimerP_start(uint32_t baseAddr)
{
    volatile uint32_t *addr;
    volatile uint32_t *twps_addr;
    int32_t status = SystemP_SUCCESS;

    if(TimerP_isValidBaseAddr(baseAddr) == false)
    {
        DebugP_logError("TimerP_start: invalid baseAddr\r\n");
        status = SystemP_FAILURE;
    }
    else
    {
        addr = (uint32_t *)(baseAddr + TIMER_TCLR);
        twps_addr = (uint32_t *)(baseAddr + TIMER_TWPS);

        while((*twps_addr & TIMER_TCLR_PEND_MASK) == TIMER_TCLR_PEND_MASK)
        {}
        /* start timer */
        *addr |= (0x1U << 0);
        while((*twps_addr & TIMER_TCLR_PEND_MASK) == TIMER_TCLR_PEND_MASK)
        {}
    }

    return status;
}

int32_t TimerP_stop(uint32_t baseAddr)
{
    volatile uint32_t *addr;
    volatile uint32_t *twps_addr;
    int32_t status = SystemP_SUCCESS;

    if(TimerP_isValidBaseAddr(baseAddr) == false)
    {
        DebugP_logError("TimerP_stop: invalid baseAddr\r\n");
        status = SystemP_FAILURE;
    }
    else
    {
        addr = (volatile uint32_t *)(baseAddr + TIMER_TCLR);
        twps_addr = (uint32_t *)(baseAddr + TIMER_TWPS);

        while((*twps_addr & TIMER_TCLR_PEND_MASK) == TIMER_TCLR_PEND_MASK)
        {}
        /* stop timer */
        *addr &= ~(0x1U << 0);

        while((*twps_addr & TIMER_TCLR_PEND_MASK) == TIMER_TCLR_PEND_MASK)
        {}
    }

    return status;
}

uint32_t TimerP_getCount(uint32_t baseAddr)
{
    volatile uint32_t *addr;
    uint32_t value;

    if(TimerP_isValidBaseAddr(baseAddr) == false)
    {
        DebugP_logError("TimerP_getCount: invalid baseAddr\r\n");
        value = 0U;
    }
    else
    {
        addr = (volatile uint32_t *)(baseAddr + TIMER_TCRR);
        value = *addr;
    }

    return value;
}

uint32_t TimerP_getReloadCount(uint32_t baseAddr)
{
    volatile uint32_t *addr;
    uint32_t value;

    if(TimerP_isValidBaseAddr(baseAddr) == false)
    {
        DebugP_logError("TimerP_getReloadCount: invalid baseAddr\r\n");
        value = 0U;
    }
    else
    {
        addr = (volatile uint32_t *)(baseAddr + TIMER_TLDR);
        value = *addr;
    }

    return value;
}

int32_t TimerP_clearOverflowInt(uint32_t baseAddr)
{
    volatile uint32_t *addr;
    uint32_t value = (0x1U << TIMER_OVF_INT_SHIFT);
    int32_t status = SystemP_SUCCESS;

    if(TimerP_isValidBaseAddr(baseAddr) == false)
    {
        DebugP_logError("TimerP_clearOverflowInt: invalid baseAddr\r\n");
        status = SystemP_FAILURE;
    }
    else
    {
        /* clear status for overflow interrupt */
        addr = (volatile uint32_t *)(baseAddr + TIMER_IRQ_STATUS);
        *addr = value;

#ifdef ENABLE_DPL_TIMER_FAULT_INJECTION
        /* Fault handler for injecting fault for DPL Timer */
        TestDplTimer_faultInjectStubHandler((uint32_t*)addr);
#endif

        /* [MCUSDK-177] read back and make sure interrupt was indeed cleared, if not clear it again
         */
        if((bool)(*addr & value) == true)
        {
            *addr = value;
        }

        #if 0 /* should not be used for level interrupts */
        /* apply SW EOI */
        addr = (volatile uint32_t *)(baseAddr + TIMER_IRQ_EOI);
        *addr = 0;
        #endif
    }

    return status;
}

uint32_t TimerP_isOverflowed(uint32_t baseAddr)
{
    uint32_t val;

    if(TimerP_isValidBaseAddr(baseAddr) == false)
    {
        DebugP_logError("TimerP_isOverflowed: invalid baseAddr\r\n");
        val = (uint32_t)SystemP_FAILURE;
    }
    else
    {
        /* get status for overflow interrupt */
        val = *(volatile uint32_t *)(baseAddr + TIMER_IRQ_STATUS_RAW);
        val = ((val >> TIMER_OVF_INT_SHIFT) & 0x1U);
    }

    return val;
}

