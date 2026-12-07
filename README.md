# The Mo-Town (VST3 / AU)

FM electric piano instrument with the 3D studio interface. Logic Pro loads the AU, FL Studio loads the VST3.

## Get the Mac and Windows builds
Push this folder to a GitHub repository. The workflow in .github/workflows builds a universal macOS AU and VST3 and a Windows VST3. Download them from the Actions tab.
Or build locally: ./build_mac.sh on a Mac, build_windows.bat on Windows.

## Install
- Logic Pro: copy "The Mo-Town.component" to ~/Library/Audio/Plug-Ins/Components, restart Logic, add a Software Instrument track, AU Instruments > Mo-Town Audio.
- FL Studio (Windows): copy "The Mo-Town.vst3" to C:\Program Files\Common Files\VST3, then Options > Manage plugins > Find plugins.
- FL Studio (Mac): copy the .vst3 to /Library/Audio/Plug-Ins/VST3.

## Using it
- Play from your MIDI keyboard or the DAW. Every control is automatable, state saves with the project.
- Tape Loop (FX tab) records your performance. The WAVEFORM tab shows it. Drag the button into a DAW track to drop it in as MIDI, or use Save .mid.
- VIEW cycles STUDIO, KEYS and the side-angle ROOM view.

## Tested
Offline engine render test (Tests/RenderTest.cpp), pluginval strictness 10 on the Linux VST3 including editor open and close.
