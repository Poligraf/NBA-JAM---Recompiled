NBA JAM RECOMP for the Pandory DX  (test build)
===============================================
Midway's NBA Jam arcade games on a TMS34010 emulator (https://github.com/PocketLucho/NBA-JAM---Recompiled, built from commit
1ef95ecf784db1df667c02850ff082843e52ea9b). No game data is included.

GAMES
  Copy your ROM files into   <card>/pandory/nbajam/roms/   (a folder or zip per game is fine, sub-folders too):
    MAME romsets: nbajam.zip, nbajamte.zip, nbahangt.zip, nbamht.zip
    or the ZIPs of the public source repositories of NBA Jam Tournament Edition, its Special Edition and NBA Hangtime.
  The program recognises the files by their checksums. Another folder can be set with  rom_dir=  in nbajam_recomp.ini.
  To start one game at once:  nbajam.sh --game nbajamte   (nbajam, nbajamte, nbajamse, nbahangt, nbamht).

CONTROLS (the cabinet)
  Player 1: arrows, button 1 (A) = shoot, button 2 (B) = pass, button 3 (C) = turbo, 1 = Start, I = coin
  Player 2: PageUp/PageDown/Home/End, K = shoot, L = pass, M = turbo, 2 = Start, 9 = coin
  1 + 2 pressed together: the pause menu (cheats, video, controls, DIP switches). In menus: arrows move, A (or K) chooses,
  B (or L) goes back, D / E change tab. All keys can be changed in the menu. The first start shows
  "CMOS invalid - factory settings restored": press a button. Use the DIP switches page for free play.

SPEED
  The YM2151 sound chip is generated on a second thread (the sound is two frames late, otherwise identical). If anything
  sounds wrong, add  NBA_THREADS=0  in front of NBA_PROFILE=1 in nbajam.sh to turn it off. The program is built with
  profile-guided optimisation from a run of Tournament Edition; the other games run, but with less tuned code.

FILES
  nbajam.log            launcher log, with the last lines of the game's own log nbajam_recomp.log, which holds the timing line
                        "profile: .. fps | emulation .. ms | drawing .. ms | .. frames late"  (an empty file "nolog" stops it)
  nbajam_recomp.ini     settings, saves/ NVRAM, screenshots/ pictures
  The emulation runs the original 54.7 Hz of the boards; the timing line says whether the device keeps up.

Licence: BSD 3-Clause (LICENSE.txt, licenses/).
