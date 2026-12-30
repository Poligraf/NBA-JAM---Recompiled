NBA Jam module builder for the Pandory DX (Windows)
===================================================

OPTIONAL: NBA Jam runs at full speed on the Pandory DX without this. This gives it some spare room for busy moments: it
translates the game's program from YOUR OWN ROM
into ARM code, which the game then uses instead of interpreting the original program. That code comes from your ROM, so it
cannot be handed out ready-made; it is built on your computer, and nothing leaves it.

WHAT YOU NEED
  * The game: nbajam.zip from the release, extracted onto the Pandory's card (the game folder pandory/nbajam/ must exist).
  * A Windows 10 (version 2004 or newer) or Windows 11 PC, Intel or AMD, with an internet connection and about 4 GB free.
  * Your ROM sets in one folder: the MAME zips nbajam.zip, nbajamte.zip, nbahangt.zip or nbamht.zip, or the zips of the public
    source repositories of NBA Jam Tournament Edition (also its Special Edition) and Hangtime. Files are recognised by checksum;
    names do not matter. Another version of a game is reported, not built.

HOW
  1. Right-click the downloaded zip and choose "Extract All". Do not run anything from inside the zip.
  2. Double-click "Build NBA Jam modules (Windows).bat". (If Windows says it protected your PC: "More info", then "Run anyway".)
     A window asks for the folder with your ROM zips. (Or drop that folder onto the .bat file.)
  3. FIRST TIME ONLY, two things may happen:
       a) It offers to install WSL/Ubuntu (Windows' own Linux, free, from Microsoft). Answer Y. Windows asks for administrator
          rights and may ask to restart. Ubuntu opens and asks you to make up a user name and a password (nothing shows while
          you type the password; remember it). Close Ubuntu, then do step 2 again.
       b) It says that a few tools are missing and asks "Install them now?". Answer Y and type the Ubuntu password you made.
  4. Wait until it says DONE (about 3 to 5 minutes per game). A folder opens.
  5. Copy the folder "pandory" from it onto the top level of the Pandory's SD card or USB stick. If Windows asks, merge the
     folders. It adds pandory/nbajam/recomp/<game>.so. Eject the card properly.

TIME  About 3 to 5 minutes per game, plus the first-time set-up above. Each run builds every game it finds again.

SAFE
  Each module is checked on your PC before it is kept: the first 6000 frames of the game, played with a script, must come out
  identical to the original program's (picture and memory). A game that does not pass is reported and gets no module.
  Your ROM folder is only read. When it ends (also after an error, Ctrl+C or a closed window) everything the build made is
  removed, in Windows and in Ubuntu. What stays: the "output" folder next to this file (the modules, and the log of a game that
  failed) and Ubuntu with the tools installed by the first-time step. The files made from your ROMs are for you only: do not
  pass them on.

IF YOU WANT TO UNDO IT
  Delete pandory/nbajam/recomp/ on the card: the game goes back to the original program.

IF SOMETHING GOES WRONG
  Take a picture or copy of the whole black window and send it, with output\logs\<game>.log if there is one. With an empty file named "debug" in
  pandory/nbajam/ on the card, the game writes nbajam.log there; it says "recomp <game>: attached" when a module is used, or why not.

Source and licences: source\ (LICENSE), the compiler in sdk\gcc13 is GCC 13.3 from Ubuntu 24.04 (GPL, its sources are Ubuntu's).
