# LiquidFVD

FVD++ (open FVD) by Stephan "Lenny" Alt, extended by Vivent Group.

## Download (macOS)

**Easiest:** open Terminal and paste

```
curl -fsSL https://raw.githubusercontent.com/Vivent-Group/LiquidFVD/master/install.sh | bash
```

It downloads the latest release into `/Applications` and starts it, without any Gatekeeper block
(curl downloads are not quarantined).

**Or via DMG** (Releases, right-hand side of the repository page): open `LiquidFVD-v…-macOS.dmg`,
drag **LiquidFVD** onto the **Programme** (Applications) folder next to it, eject the DMG and start
LiquidFVD from Applications. Do not run it straight from the DMG: it crashes when the DMG is ejected.

The app is not notarized by Apple, so after a browser download macOS blocks the very first start
("cannot be opened … move to Bin?" > click **Done**, not Bin). Allow it once:
- System Settings > Privacy & Security > scroll down > **Open Anyway**, or
- in Terminal: `xattr -dr com.apple.quarantine /Applications/LiquidFVD.app`

After that LiquidFVD **updates itself**: it checks GitHub on start (at most once a day, can be
switched off in Options) and via Help > Check for Updates, downloads the new version, replaces
itself and restarts. Your open project is saved to its autosave backup first.

Native for Apple Silicon (M1/M2/M3/M4). Every merge into `master` publishes a new release
automatically. A Windows build can be started by hand (Actions > "Windows build" > Run workflow).

Existing `.fvd` projects open unchanged, and files saved here still open in the original FVD++.
LiquidFVD has its own app identity, so it can be installed next to an old FVD++.

## What's new compared to FVD++ 0.79

- **Autosave** - 4 rotating backups (interval and count in Options) in `<project>/Backups/`;
  a backup right after opening; unsaved work goes to `Documents/LiquidFVD/Autosave`.
- **Project folders** - New / Save As create `MyCoaster/MyCoaster.fvd`.
- **Dark mode** - Edit > Dark Mode (Ctrl+Shift+D), graphs included.
- **Graph editing like dough** - grab a line anywhere and pull it. *Keep formula* on: the
  transition keeps its type (a hill gets higher / lower, its top moves sideways; a ramp bends,
  its ends stay). Off: a new point appears where you grab and stays where you drop it.
  Points: up/down = value, left/right = timing (diamonds = end of a hill, sideways only).
  Snaps to a grid, **Shift** = free. Right-click: add / remove a point. One drag = one undo step.
- **Music timeline** - WAV / MP3 / FLAC / M4A waveform below the graph on the same time axis.
- **Cue point** - the song position where the ride starts. With *Pre-roll* the song plays from
  its beginning and the train waits for the cue. **Set cue** (Ctrl+K) while listening starts the
  ride right then; fine-tune in 0.01 s steps or Ctrl+drag the waveform.
- **Play-along** - Play (Ctrl+P) plays the song and rides the track in POV view in sync,
  without going full screen. Stop: Ctrl+Shift+P.
- **3D flying** - right-click the 3D view, then W A S D / arrows, Q / E down / up, Shift faster, Esc to stop.
- **Updates** - LiquidFVD finds new releases on GitHub and installs them by itself (macOS).
- **Launch & Brake Run** - new section types (Add > Launch Section / Brake Run). Set target
  speed and acceleration (in g); LiquidFVD works out length and duration (e.g. "0 → 160 km/h in
  2.27 s, 100.7 m"). *Start from Zero*: the train launches from standstill. The speed really
  changes at that rate, so graphs, the info bar and the POV ride show the true launch.
  Projects with launches need LiquidFVD (FVD++ 0.79 cannot read these sections).
- **NoLimits 2 import** - Add > "Import NoLimits 2 Element (.nl2elem)". The element is rebuilt
  from editable force sections (normal / lateral g and roll speed, a linear transition every
  ~7 m, solved so the rebuilt track follows the original - typically within 1-2 m); the element
  itself is added as "(original)" for comparison. Elements carry no lifts or launches: the anchor
  speed is used as lift speed (those stretches become fixed-speed "Lift" sections).
- **Value cursor** - the ⌖ Cursor button below the graph: hover the graph or the song strip and
  the info bar shows speed, pitch, roll, y / x / **z-Accel** (z = longitudinal, the push into the
  seat) at that point; an orange ball marks it in 3D. While riding, the bar shows the train's values.
- **Song before the cue** - the song strip scrolls past the start of the ride into the part of
  the song before the cue (swipe sideways / Shift + wheel); the play head can sit there too.
- **Bookmarks** - Ctrl+M or double-click the strip. Pink = pinned to the song, orange = pinned
  to the ride. Shown in the graph and as balls above the track in 3D.
  Music and bookmarks are saved as `<project>.timeline.json` next to the project.
- **Drive physics for fixed speed** - fixed speed sections no longer set the speed hard: the
  physics keeps running and the drive pushes the train up to the target speed and holds it
  (drive force, optional brake factor). Gravity can still speed the train up past the target.
  Per section or for the whole track (Physics menu) you can switch back to the hard fixed
  speed of FVD++ to compare old projects.
- **Tilt Track** - Add > Tilt Track: the train's middle stands at the middle of a level track,
  the track tips by the tilt angle in the tilt time, the brake holds for the hold time, then the
  train rolls from 0.
- **POV seat position** - Timeline > POV Seat Position: put the camera ahead of the train's
  middle, e.g. in the front row. On a tilt track it tips along with the track.
- **Train length** - Track Properties > Train / Train length: the speed is computed from the
  mean height of the whole train, like a real train. "Universal train" takes any length, your
  own presets are kept for all projects. 0 = one point at the train's middle (FVD++).
- **NoLimits train measuring** - `tools/nolimits/LiquidFVDTrainInfo.nlvm` prints the length of a
  NoLimits 2 train for the train length field.

## Building

Qt 5.15, GLEW, glm 0.9.5 and (optionally) lib3ds. See `.github/workflows/windows-build.yml`
for a complete Windows recipe; library paths can be passed to qmake
(`GLEW_DIR=... GLM_DIR=... LIB3DS_DIR=...`), `CONFIG+=no3ds` builds without the .3ds exporter.

---

####################
# open FVD++ v0.79 #
####################

Stephan (Lenny) Alt, 2012-2016, alt.stephan@web.de

#########
# Intro #
#########

Welcome to FVD++, a next generation FVD tool inspired by newton2 (by Keith (Entropy) Cohn).
It is mainly aimed for coaster enthusiasts creating sophisticated force and geometry based coasters.
That said the tool is still development and I take no warranty of its usefulness in its current state (see License information below).

#############
# Changelog #
#############

v0.79:
- added nolimits 2 csv import
- fixed renderer bugs when importing nl1 track or nl2 csv files on osx
- fixed compilation errors on clang
- reverted performance improvements due to fatal bugs

v0.78:
- fixed export of straight sections with non zero roll transitions
- fixed camera stuttering
- fixed distance based forced sections
- first 64bit Release

v0.77 (open Source release):
- fixed export of individual sections
- fixed force based sections not saving constant speed
- changed to Qt 5.2.1, qcustomplot 1.2.1 and glm 0.9.5.1-1

v0.76 Beta:
- fixed tozero transitions to only work on the first section properly
- fixed velocity problems on some section types
- fixed NL2 exporter exporting non rotated sections (when exporting a subset of FVD sections)

v0.75 Beta:
- double spine track style
- new exporter type: NL2 exporter
- NL2 style friction parameters
- EXPERIMENTAL: export coaster to .3ds file format
- EXPERIMENTAL: "roll back to zero" transition type for force and geometric time based sections

v0.7b Beta:
- fixed having no control over the camera in OpenGL 2 mode
- FVD now loads a double-clicked project on startup if the .fvd file format is asociated with the FVD++ executable
- fixed camera having gimbal lock related issues

v0.7a Beta:
- fixed unsufficient mesh update in combination with smoothing
- fixed spine and rails disappearing at the end of the track on rare occasions

v0.7 Beta:
- added fully rendered tracks as well as several track styles
- improved drag and speed calculations
- new keybindings during fly mode (change POV position by pressing the arrow keys, B toggles the NoLimits 1 building border, F goes into fullscreen)
- several graphics options
- straight segments are now exported as one NoLimits 1 segment (please tell me if you really need the old system back)
- performance increase in track generation
- imported NoLimits 1 tracks have now simulated physics
- transition editor with mutliple y-axes

v0.6 Beta:
- added a rollspeed smoothing tool
- improved both tangent and spline exporter by a significant margin
- improved coaster physics (you can load 0.5x .fvd files but your track may be misshapen due to the new physics engine)

v0.51 Beta:
- fixed two bugs leading to crashes on most Mac and some Windows systems
- minor bug fix in the options menu and section list

v0.5 Beta:
- all new GUI
    - project tab lets you manage multiple tracks in one project
    - each track has its own management tab
    - improved graph window with tons more options
- import tracks from other FVD++ projects
- import from *.nltrack format (for now FVD++ assumes a closed track and calculates no physics)
- customizable background and track colors
- customizable ground texture (only viewable in OpenGL 3 mode)
- additional anchor point options
- improved track flexion visualization

v0.31 Beta:
- better Mac compatibility (enabled earlier OpenGL versions and removed some external dependencies)
- fixed issue with symmetric functions

v0.3 Beta:
- improved visuals for non legacy OpenGL (improved shadows and selected subsection gets a green highlight)
- added undo / redo support
- added options window
- added conversion panel window
- added roll orientation option
- added function argument option
- fixed spinning camera bug which occured on some systems
- reworked tangent exporter (new standard exporter for now)
- new Mac version (now also with OpenGL 3 support)

v0.14a Alpha:
- fixed floor in PoV mode (legacy OpenGL only)

v0.14 Alpha:
- trackwork now invariant under position and rotation changes of the anchor point
- improved visuals for non legacy OpenGL (underground track distinguishable)
- Anchor Node represents now the anchor of the track rather than the anchor of the Heartline

v0.12 Alpha:
- Mac version (64 bit only)
- new exporter option (export as spline or export with preserving tangents)
- fixed a slight bug in straight sections using non zero roll functions (section didn't preserve length of heartline)

v0.11 Alpha:
- new exporter option (threshold angle at which the exporter decides to switch to RelRoll option)
- Compatibility with OpenGL version 3.0 and lower. Visualizations will automatically be disabled! Check *.log file which OpenGL context could be created on your machine
- Fixed a bug on functions the train will never be able to reach

v0.1 Alpha:
- introduction of 4 different section types (straight, curved, force based, geometry based)
- introduction of 6 different transition types (with 12 different flavors)
- timewarping of all transition types
- Exporter to the *.nlelem format with per section exporting and variable segment lengths
- save to and load from a lightweight data format (*.fvd files) with autosaves to a (*.bak) file each time an export is performed.
- OpenGL shaders visualising important data (like forces, roll speed and track flexion).
- PoV mode enabling the ability to check the track inside FVD++


###################
# Having Trouble? #
###################

#### I can't use visualizations ####
- The visualizations use OpenGL 3.1 shader technology, make sure your graphics card / drivers support OpenGL 3.1


#### I don't know how to do XY ####
- read through the official documentation, this document should explain nearly every feature of FVD++
- Visit the FVD++ Thread on NoLimitsExchange (http://forum.nolimits-exchange.com/)


#######################
# Found a Bug / Crash #
#######################

Please let me know if you found a bug / crash either by posting in the NLE forum or by mailing me (alt.stephan@web.de).
Please include as much information as possible, try to save the track that bugged out and send me the saved .fvd file.
If the program crashed try to recreate the crash scenario and describe how you got the program to crash in a detailed way.


#############
# Thanks to #
#############

- Lucas van den Bosch for creating the official documentation and youtube tutorial channel
- Ercan "geforcefan" Akyürek for deploying and testing the tool on Mac systems
 

#######################
# License information #
#######################

FVD++, an advanced coaster design tool for NoLimits and NoLimits2
Copyright (C) 2012-2015, Stephan "Lenny" Alt <alt.stephan@web.de>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program. If not, see <http://www.gnu.org/licenses/>.

