Signal Processing
===================

.. toctree::
   :maxdepth: 1
   :hidden:
   :titlesonly:

   signal_processing/calcratio
   signal_processing/swasrc_multichannel_playback
   signal_processing/sigchain_top
   signal_processing/edge_ai_top
   signal_processing/edge_ai_add_new_model

This page lists all the examples related to usage of signal-processing applications.

.. only:: SOC_AM62DX or SOC_AM275X

   **CALCRATIO**
      - :doc:`CALCRATIO <signal_processing/calcratio>`

   **SWASRC**
      - :doc:`SWASRC Multichannel Playback <signal_processing/swasrc_multichannel_playback>`

.. only:: SOC_AM62DX

   **TISP_SIGCHAIN_RT**
      - :doc:`TISP Real-Time Signal Chain Examples <signal_processing/sigchain_top>`
   **EDGE_AI_TVM**
      - :doc:`Edge AI: TVM + DSP Multi-Model Signal Chain (Overview) <signal_processing/edge_ai_top>`
      - :doc:`DCCRN <signal_processing/edge_ai_dccrn>`
      - :doc:`GTCRN <signal_processing/edge_ai_gtcrn>`
      - :doc:`GCRN <signal_processing/edge_ai_gcrn>`
      - :doc:`VGGish <signal_processing/edge_ai_vggish>`
      - :doc:`YAMNet <signal_processing/edge_ai_yamnet>`
      - :doc:`Developer Guide: Adding a New Model <signal_processing/edge_ai_add_new_model>`
