# tympan

A drum engine in five rhythm-box styles from 1966 to 1978, with 30 kits. Every drum is made as you play it: nothing is sampled. The keys follow the stock drum layout.

This manual is for version 17 (v16.1), on OS 1.7.3 with open-field base 65 or newer. It was checked in an emulator on base 76. This version has not been run on a real unit, and no newer base has been tried.

## Install: two restarts

1. Put `tympan.pack` on the unit, from the install page or in the `packs` folder in disk mode. Keep one Tympan only.
2. Restart. Tympan writes its 30 kits. A thin grey line fills along the bottom of the screen. Wait until it is gone, about 15 seconds, and don't switch off before.
3. Restart once more. The kits show up in the drum browser on this start.

> The kits use 30 of your 500 sounds and about 2.6 MB. If that would leave fewer than 20 sounds free, Tympan writes none.

## Open a kit

`shift` + `1` to `8`

Pick a drum slot you don't mind losing: browsing loads each kit into the slot, as it does with stock kits.

1. In drum mode, hold `shift` and press the slot's number.
2. Turn `blue` to the folder **TYMPAN**.
3. Turn `ochre` to a kit, `01 SAMBA` to `30 TEMPLE`.
4. Press the drum key and play.

To pick the engine without a kit from the browser, load an ordinary drum kit, press `shift` + `T1` and choose **TYMPAN**. On base 76 don't start from dbox. That list has no presets: the kits are in the drum browser.

## Engines and kits

- `blue`: click for the next engine, `shift` and click for the previous, `shift` and turn for the six kits of this engine

| Engine | Kits |
|---|---|
| MP-7 | samba, mambo, twist, parade, ballad, cosmos |
| Ace | foxtrot, beguine, bolero, hustle, parlour, lullaby |
| Maestro | slow fox, swing, jive, dixie, go go, soul |
| ER-9 | march, fox, shuffle, cha cha, slow beat, trim |
| CR-78 | waltz, bossa, rhumba, disco, leak, temple |

> Changing kit or engine loads that kit's own values, and your changes are gone. Save the drum sound first if you want to keep them.

## The knobs

- `blue`: transient, the click and attack
- `ochre`: decay, how long the drums ring
- `grey`: body, tuning and weight
- `orange`: age, dust and darkening

With `shift` held:

- `ochre`: metal, the cymbals and hats
- `grey`: drive
- `orange`: human, how much the hits vary

One click of a knob moves a value by two. You can always turn back to exactly where the kit started, and to 0 and 100. Drive changes the character most above 80.

## Choke and lock

Press `ochre`, `grey` or `orange` to cut the drums that are ringing.

Hold `shift` and press one of the same three knobs for the lock. It keeps every value near the kit's own, as narrow as the old boxes were, and holds drive at 20 or below. The shape in the middle of the screen turns red. Do it again to unlock. The lock stays on when you change kits, and it is saved with the sound.

## If the drums are silent after a restart

Press the slot's number key once. Tympan comes back with your settings.

This can happen if you switch off while the drum is the active instrument: the slot comes back as the silent stock sampler. In the emulator, base 76 does the same with its own example drum, so it is not only Tympan. Switch off from synth and it doesn't happen.

## Good to know

- The kits are loud on purpose. At full velocity a groove can clip a few samples on the way to tape, and at the far ends of transient it clips much more. Turn the level down before you record.
- An LFO that moves **lock** can clip hard.
- **space** is still in the LFO's list of targets but does nothing. Drive took its place.
- `23 SLOW BEAT` may show as `23 SLOW BEA` in the browser.
- A kit you delete stays deleted, and Tympan does not write it again. It never writes over a kit of yours that is intact.
- Without the pack, the kits stay in the list and make no sound.

## Remove it

Delete `tympan.pack` on the install page or from the `packs` folder in disk mode, and restart. The 30 kits stay until you delete them.

If a pack stops the unit from starting properly, hold the help key while you switch on: it starts without any packs, that one time.
