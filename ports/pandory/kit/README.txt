NBA Jam module builder for the Pandory DX
=========================================

OPTIONAL: NBA Jam runs at full speed on the Pandory DX without this. This gives it some spare room for busy moments: it
translates the game's program from YOUR OWN ROM
into ARM code, which the game then uses instead of interpreting the original program. That code comes from your ROM, so it
cannot be handed out ready-made; it is built on your computer, and nothing leaves it.

WHAT YOU NEED
  * The game: nbajam.zip from the release, extracted onto the Pandory's card (the game folder pandory/nbajam/ must exist).
  * A 64-bit Linux PC with glibc 2.38 or newer (Ubuntu 24.04, Debian 13, Fedora 39, Arch / Manjaro or newer),
    g++ and make (it offers to install them), and about 1 GB free while building.
  * Your ROM sets in one folder: the MAME zips nbajam.zip, nbajamte.zip, nbahangt.zip or nbamht.zip, or the zips of the public
    source repositories of NBA Jam Tournament Edition (also its Special Edition) and Hangtime. Files are recognised by checksum;
    names do not matter. Another version of a game is reported, not built.

HOW
  1. Unpack:  tar xzf nbajam-module-builder-linux.tar.gz
  2. Run:     ./nbajam-module-builder/build-modules.sh        (or give the ROM folder:  ./build-modules.sh /path/to/roms)
  3. Copy  nbajam-module-builder/output/pandory  to the root of the Pandory's USB stick or SD card; it merges with what is there
     and adds pandory/nbajam/recomp/<game>.so.
  Windows: use nbajam-module-builder-windows.zip instead. Mac: not made yet.

TIME  About 3 to 5 minutes per game. Each run builds every game it finds again.

SAFE
  Each module is checked on your PC before it is kept: the first 6000 frames of the game, played with a script, must come out
  identical to the original program's (picture and memory). A game that does not pass is reported and gets no module.
  Your ROM folder is only read. When it ends (also after an error, Ctrl+C or a closed window) everything the build made is
  removed: the build folder and the code translated from your ROMs. What stays: output/pandory (the modules) and output/logs
  for a game that failed. The tools installed by the first step stay.

IF YOU WANT TO UNDO IT
  Delete pandory/nbajam/recomp/ on the card: the game goes back to the original program.

IF SOMETHING GOES WRONG
  Send output/logs/<game>.log and the text the window printed. With an empty file named "debug" in
  pandory/nbajam/ on the card, the game writes nbajam.log there; it says "recomp <game>: attached" when a module is used, or why not.

Source and licences: source/ (LICENSE), the compiler in sdk/gcc13 is GCC 13.3 from Ubuntu 24.04 (GPL, its sources are Ubuntu's).
