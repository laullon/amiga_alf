# Power-on and return to A.L.F.

## Power-on with stock FlashFloppy 3.44

A complete power cycle also starts the Gotek again when it is powered by the Amiga. Use a static startup image so FlashFloppy mounts A.L.F. even when a game was the last disk used. The existing no-HDD setup then boots the A.L.F. disk from DF0. A reset that leaves Gotek power on belongs to the warm-return test.

1. Copy the corrected launcher to `ALF/ALF.ADF` on the USB. Keep it alongside the game folders since FlashFloppy 3.44 resolves game folder names relative to the launcher. Keep `ALFCAT.BIN` at the USB root.
2. Place [INIT_A.CFG](../examples/flashfloppy/INIT_A.CFG) in `FF/` if that directory exists, or at the USB root otherwise. The file names the image relative to the root, without a leading slash.
3. In the same directory, merge the settings in [FF.CFG.fragment](../examples/flashfloppy/FF.CFG.fragment) into `FF.CFG`. Keep the existing interface, display, timing and button settings. Save the original configuration before changing it.
4. Verify the copied image and configuration, eject the USB, then test on the Amiga.

FlashFloppy 3.44 copies the static path from `INIT_A.CFG` into its current-image file `IMAGE_A.CFG` during media initialization. While playing, FlashFloppy can still save the current game or disk in `IMAGE_A.CFG`. The next initialization reloads the static path. [Tagged startup code](https://github.com/keirf/flashfloppy/blob/v3.44/src/main.c#L1361-L1538) · [Tagged configuration example](https://github.com/keirf/flashfloppy/blob/v3.44/examples/FF.CFG)

For the first physical test, boot with the setup above, launch a game, wait for disk activity to stop, and turn the Amiga off and on. A pass means the Gotek shows `ALF.ADF` and A.L.F. reaches the library without any selector action. Repeat from disk 2 of a multidisk game. Removing the static configuration requires restoring the original keys explicitly because FlashFloppy stores options in its flash. [Configuration persistence](https://github.com/keirf/flashfloppy/wiki/FF.CFG-Configuration-File)

## Warm return with stock firmware

Select `ALF.ADF` on the Gotek and press **Ctrl–Amiga–Amiga** once the image is mounted. On the OLED, use **Exit to Selector** if the rotary press opens the Eject Menu, then use the game's `..` entry to return to `ALF`. While the game image remains mounted, a keyboard reset can boot that same image again. [Tagged eject menu](https://github.com/keirf/flashfloppy/blob/v3.44/src/main.c#L2470-L2602)

## Warm return shortcut prototype

The [small FlashFloppy 3.44 patch](../firmware/flashfloppy-v3.44-load-startup.patch) adds **Load Startup** to the OLED Eject Menu when the native startup setup above is active. The item is one detent left of the menu header. Wait for the game to finish disk writes, open the menu, select **Load Startup**, wait for the display to show `ALF.ADF`, then press **Ctrl–Amiga–Amiga**. The menu action restarts the Gotek so that it reuses its normal static mount path. The keyboard shortcut restarts the Amiga. During ordinary play, the selector still works within the chosen game folder.

The patch builds for the STM32F105. An earlier prototype worked on the development Gotek. Repeat the following checks on the final release candidate. A warm-return pass requires the shortcut to work from both a single-disk game and disk 2 of a multidisk game. Launch from A.L.F. and a normal in-game disk swap must still work.

## Automatic keyboard-only return

FlashFloppy's Amiga/Shugart floppy inputs expose floppy activity. There is no dedicated Amiga system-reset input in the stock interface. A disk seek, idle interval or motor transition cannot by itself identify a keyboard reset. The launcher also generates an intentional reboot that must still boot the game. [FlashFloppy 3.44 Shugart inputs](https://github.com/keirf/flashfloppy/blob/v3.44/src/gotek/floppy.c) · [Reset experiment](reset-experiment.md)

Kickstart 1.3 offers reset-resident RAM facilities. Supporting a cooperative program with one of those facilities would leave a compatibility gap for games that take over memory and the system environment. Treat that as a research candidate and keep keyboard-only return open until it passes the [reset experiment](reset-experiment.md). [Commodore ROM Kernel Reference Manual 1.3](https://erikarn.github.io/amiga/docs/Amiga_ROM_Kernel_Reference_Manual_v1.3.pdf#page=63)
