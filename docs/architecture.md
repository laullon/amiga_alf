# Provisional architecture

Desktop manager → catalog/assets on FAT USB → Gotek/FlashFloppy → floppy interface → native Amiga launcher.

Start with stock Direct Access and the existing HxC selector as a reference. It already bridges USB sectors to a host FAT implementation. A custom firmware RPC layer is an option only after measuring the stock route; the earlier GET_GAME_COUNT/BOOT_GAME proposal is not an implemented FlashFloppy API.

The Amiga side owns graphics/input and a bounded catalog reader. Desktop tooling prepares metadata and planar artwork. FlashFloppy owns disk emulation and image selection. Phase zero JSON is not a final runtime format. Paginated/bounded memory access and measured artwork latency are required before committing a binary format.

HxC slots are a candidate for multidisk sessions; regenerating slot assignments requires correct FAT/cluster semantics and safe config writes. Do not assume a pathname list can replace HXCSDFE.CFG. Stock name-selection support also exists, but path behavior and success acknowledgement need further validation.

Proposed states: MENU → PREPARING → BOOT_ARMED → PLAYING. Preparation failure stays in MENU. Only acknowledged selection may arm boot. The launcher reboot consumes the arm; a later independently detected reset would return to MENU. **This state model has no verified reset event source and is not implemented.** Inactivity, motor-off and track-zero seeks are not accepted as reliable reset signals.

A software-only return policy may prove impossible for arbitrary games. Manual slot-zero return is the documented stock fallback, not fulfillment of automatic return. Do not advertise R5 as solved.

A 320×256 five-bitplane framebuffer needs 51,200 bytes; two need 102,400 before alignment and other allocations. RAM layout, code, FAT buffers and disk DMA memory must be budgeted on target. Boot priority is an Amiga/Kickstart concern, distinct from Gotek startup image selection; exact KS1.3 behavior remains unverified.
