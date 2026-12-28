# middle finger

The black keys play patterns too. In the stock FINGER sequencer you get 24 pattern keys instead of 14, and any two of them play at once.

This manual is for version 12 (v6.5), on OS 1.7.3. It was checked in an emulator on open-field base 76. This version has not been run on a real unit, and no newer base has been tried.

> **Don't use it together with seqbank.** Both want the help key on FINGER, and Middle Finger gets it. seqbank's Finger banks can't be reached. If you want those banks, don't install both.

## Play

Pick FINGER as the sequencer and switch it on. Hold any white or black key, and hold a second one to play two patterns together. They play from the finger, sound, mixer and tape screens.

The keys that play light up on the little keyboard on the screen. The clock, swing, tape sync and recording are the stock sequencer's own. In record, pressing a black key first starts the take, as a white one does.

- Two patterns is the stock sequencer's limit. A third key takes the place of the second.
- Only the unit's own keys play black patterns, not MIDI.
- An empty black key lights while you hold it and plays nothing.

## Two keys, three ways

Turn `orange` on the finger screen for the stock play mode:

| Mode | A second key |
|---|---|
| JOIN | plays along with the first |
| REPLACE | takes over |
| FILL-IN | plays one loop. Press it again for another |

`orange` pressed is stock HOLD. Tap keys to keep them playing, and tap one again to stop it. Switching HOLD off stops everything.

## Operations: hold help

`help` + a black key

Each black key is an operation while you hold `help` on the finger screen. Pressing one shows what it will do, letting it go does it. Let go of `help` first to cancel.

| Black key, left to right | What it does |
|---|---|
| 1 UNDO | takes back the last change, up to 16 |
| 2 REDO | brings it back |
| 3 COPY | copies the selected pattern |
| 4 PASTE | writes it over the selected pattern |
| 5 VARY | makes a variation in an empty key of the same colour, or in place if none is empty |
| 6 RESTORE | puts the pattern back as it was when you came to the page |
| 7 PAGE- | the page before |
| 8 PAGE+ | the next page |
| 9 SAVE | keeps a copy of the whole page |
| 10 LOAD | brings that copy back |

The selected pattern is the last pattern key you pressed. If the screen says **HOLD OFF FIRST**, switch HOLD off and try again. `shift` + `help` is still the stock guide.

## Pages

Synth and drum have eight pages each, 24 patterns to a page. They save themselves.

- Page 1: your stock patterns on the white keys, and empty black keys
- Pages 2 to 4: filled with patterns the first time you open them
- Pages 5 to 8: empty, for you

The white or black patterns of a factory page are filled again only when all of that colour are empty, so one note of yours keeps them. To get a factory page back, hold `help` and hold RESTORE for about a second. UNDO brings your version back.

## Edit a pattern

Press a pattern key to select it. White patterns are edited as on a stock unit. For a black one, hold `shift`:

- `blue`: turn to move the cursor, click to erase the step
- `grey`: the pattern's length

Press a key with `shift` held to put that note at the cursor. A strip of dots shows the steps. You don't hear the note as you put it in.

> A black pattern is saved about a second after you change it. Wait a moment before you switch off.

## Install and remove

1. Back up `op1.json` and the `middle finger` folder first, if you can reach them.
2. Put `middle-finger.pack` on the unit, from the install page or in the `packs` folder in disk mode. Keep one Middle Finger only.
3. Restart.

To remove it, delete the pack and restart. The stock sequencer is as it was, and your black patterns stay in the pack's folder.

If a pack stops the unit from starting properly, hold the help key while you switch on: it starts without any packs, that one time.

## Good to know

- The little keyboard shows both halves folded into one. When your two keys are in different halves, both positions and both dots light, but not which key is in which half.
- In FILL-IN a key stays lit while you hold it, even after its one loop is over.
- A key pressed and let go while `shift` is held may stay silent.
- With HOLD on and very many keys kept, a new key can stay silent until you press it again.
- If the power goes while you hold a black key, the white pattern it borrowed can be left changed. Under HOLD it is put back at the next start.
