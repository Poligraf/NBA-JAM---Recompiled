NBA JAM RECOMP for the Pandory DX  (test build)
============================================================================
Midway's NBA Jam and NBA Hangtime arcade games on emulated T-Unit / Wolf-Unit boards
(https://github.com/PocketLucho/NBA-JAM---Recompiled, commit 1ef95ecf). No game data is included.

GAMES
  Copy your ROM files into   <card>/pandory/nbajam/roms/   (a folder or zip per game, sub-folders too):
    MAME romsets: nbajam.zip, nbajamte.zip, nbahangt.zip, nbamht.zip
    or the ZIPs of the public source repositories of NBA Jam Tournament Edition, its Special Edition and Hangtime.
  The program recognises the files by their checksums. Another folder:  rom_dir=  in nbajam_recomp.ini.
  Straight into one game:  nbajam.sh --game nbajamte   (nbajam, nbajamte, nbajamse, nbahangt, nbamht).

CONTROLS
  Player 1: arrows, button 1 (A) = shoot, 2 (B) = pass, 3 (C) = turbo, 1 = Start, I = coin
  Player 2: PageUp/PageDown/Home/End = up/down/left/right, K = shoot, L = pass, M = turbo, 2 = Start, 9 = coin
  Free play is on, so Start is enough. With free play off (menu, MACHINE page) Start puts a coin in by itself.

  PAUSE MENU:  Start 1 + Start 2 together, or Start + Select of one player
  QUIT:        hold Start, then button 4 (D; player 2: N)
  In menus:    directions move, button 1 chooses, button 2 goes back, buttons 4 / 5 change tab,
               Start or Select alone goes back
  The first start shows "CMOS invalid - factory settings restored": press a button.
  The volume knob sets the volume.

SPEED AND PICTURE
  FASTER (optional): the module builder (nbajam-module-builder-linux.tar.gz, or -windows.zip; separate downloads) translates the
  game's program from YOUR ROM on a PC and gives pandory/nbajam/recomp/<game>.so, to copy onto the card. The log then says
  "recomp <game>: attached". Delete the recomp folder to go back to the original program.
  The boards run at 54.7 Hz. A picture is left out when the game falls behind (never two in a row).
  Switches, to put before  NBA_PROFILE=1  in nbajam.sh:
    NBA_FRAMESKIP=0   draw every frame
    NBA_OVERLAP=0     never start the next frame while a picture is still being drawn (slower)
    NBA_THREADS=0     make the FM sound on the main thread (if anything sounds wrong)
    NBA_SOUND_THREAD=0  run the sound board on the main thread (NBA Jam and T.E.; slower)
    NBA_SCALE=integer | fit | stretch

FILES
  norecomp            an empty file with this name makes the game ignore recomp/ (the original program; the log says so)
  nbajam.log          the log, with a "profile:" line every 120 frames (an empty file "nolog" turns it off)
  nbajam_recomp.ini   settings (delete it to reset);  saves/  NVRAM;  screenshots/

Licences: LICENSE.txt and licenses/.
