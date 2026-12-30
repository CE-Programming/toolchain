# Add experimental host isochronous transfers to usbdrvce

References #824.

This adds host isochronous OUT support through the existing `usb_ScheduleIsochronousTransfer()` API. usbdrvce handles DMA descriptors, periodic scheduling and completion callbacks; audio-specific code remains separate. The implementation is opt-in.

In instrumented CEmu, it completed 60,000 consecutive OUT packets at 1 ms intervals with byte-exact payloads, alongside bulk, interrupt and control transfers. Tests also cover cancellation, alternate-interface changes, cleanup and late event polling. The default build is byte-identical to upstream.

Currently limited to one full-speed root-port endpoint, one packet per request and single-page DMA buffers. Physical DMA ownership, timeout recovery, IN length handling and hub support still need work. This is a draft for review, not a hardware-ready driver.

Feedback on scheduling, descriptor ownership and callback semantics would be appreciated.

ISOCE was developed under the direction of Oldhimaster1 with AI assistance in implementation, debugging and automated testing. Oldhimaster1 conducted physical hardware testing and successfully validated sustained isochronous USB audio playback on the TI-84 Plus CE. These physical tests used the standalone ISOCE library; the integrated driver results above are from CEmu. The driver changes are proposed under the toolchain's existing LGPL-3.0-or-later terms; the GPL audio backend and emulator fixtures are separate.
