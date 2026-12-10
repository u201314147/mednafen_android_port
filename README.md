# Android build

Here AleEdu AKA AlexNewbie378, i used copilot fusion and VS Code to do this real!, thanks to everyone on CTR Online Group, i think this build can help to anyone who whants to play mednafen on their phones!
 
This project uses the SDL2 Android activity and Java sources from the SDL2 source tree at:

`../SDL-release-2.32.10/SDL-release-2.32.10`

Open this directory in Android Studio and build the `app` configuration. The build is pinned to NDK `30.0.16248370` and CMake `3.22.1`.

The launcher lets the user select a `.cue` file through Android's document picker and starts it in the Mednafen PSX core. Before starting, **Activar multitap** controls `psx.input.pport1.multitap` in the app's `mednafen.cfg` (enabled writes `1`, disabled writes `0`). **Desactivar audio** skips SDL audio initialization, device and output-buffer allocation, and audio sample output; it is off by default. The PSX core still updates internal SPU state and timing for compatibility. Alternatively, select a `.cfg` with **Seleccionar archivo CFG** and enable **Leer CFG externo**. Mednafen then loads that configuration instead of the app's `mednafen.cfg`; launcher multitap and netplay values are ignored, while **Iniciar online** can still request a connection using settings from the selected CFG. The picked file is copied into app storage as a working copy, and runtime changes are saved to that copy rather than the original document. The PSX BIOS files must be available to the core.

The launch screen includes fields for `netplay.gamekey`, `netplay.host`, `netplay.nick`, and `netplay.password`, defaulting to `14478`, `mednafen-peru.ddns.net`, `Nickname`, and an empty password. **Iniciar online** and **Activar multitap** are enabled by default. Enable **Iniciar online** to append the `connect` launch option and connect to the configured host after the game loads. The password field is masked.

During gameplay, press `T` on a connected keyboard or tap **Abrir teclado** in the SDL activity to open the netplay command console and Android text keyboard. Press Enter to submit a command and Escape to close the console. Use `/help` to list commands. To use chat, connect to a netplay server with `/server [host] [port]`.

Tap **Configurar mando** in the SDL activity to start controller mapping; it triggers the same action as `Alt+Shift+1`. Follow the on-screen prompts and press each controller button or move each stick in order. The mapping is stored in `mednafen.cfg` when it is completed and saved again when you tap **Salir**. Existing mappings from the older `psx-input.cfg` file are migrated when no mapping is present in `mednafen.cfg`.

Hope u enjoy this version!, this is an early version of the emulator android version and can have more functionalities later!.

Adicional notes:

I tested it on a Moto Edge 30 pro and runs fine in offline gameplay.
When i use online, i turn on the disable sound option because it cause a lot of ping, when u disable it will works very well (with mobile data also)
Another problem i got is when running any psx Game, the Game boots to memory card, u can skip this screen when someone else from pc version enters to the same online game with same host and gamekey, then u enter from mobile after the PC version and sync savestste to play online, u can also go offline with /quit command and play the psx game for testing or performance, anyways, this is intended for netplay of any psx Game for android not offline.
I hope in future releases got this problem solved, and better performance for more devices.

Have a nice day/night

-AleEdu AKA AlexNewbie378
