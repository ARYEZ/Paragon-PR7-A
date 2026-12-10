# Changelog

Each version's notes appear on its GitHub Release page.

## 0.6.0

PR7-I 0.9.0, the GUITAR page's ART STYLE and BACKGROUND, with pictures of PR7-A's own body:

- **ART STYLE: a second look for the GUITAR page.** SETTINGS has a new ART STYLE section. **TRON** is the glowing
  guitar on its red grid, exactly as before (the default). **COMIC** is the same guitar painted like a poster:
  copper-orange metal binding, frets and hardware, two accent stripes across the body in the family's pink-to-orange
  gradient, all seven strings drawn bold in their colours, a black ink outline, and the grid redrawn in comic ink with
  halftone dots and a hard drop shadow.
- **BACKGROUND: your own picture behind the guitar.** CHOOSE PICTURE... takes any JPG or PNG and puts it behind the
  guitar in either style. It's shown as it is, with its colours untouched, scaled to fill the window and cut at the
  edges that don't fit (a 16:9 picture, such as 3200 x 1800, fits exactly). PR7-A keeps its own copy, so the original
  can be moved or deleted. GRID switches back to the style's own grid; YOUR PICTURE switches to the picture again.
- The choices are saved on this computer, like FINISH, so every PR7-A you open uses them. They aren't part of a
  project or a preset.
- The frets and strings are in the same place in every look, so notes, the hand window and the capo line up whatever
  you choose. Nothing about the sound changed.

## 0.8.3
## 0.5.2

- **The header shows the PR7-A mark alone**, at the left where the word PARAGON was: PARAGON is off every family app's header (the owner's choice). The plug-in's name (how DAWs find it) and the pedal's badge are unchanged.

## 0.5.1

- **CHECK FOR UPDATES works when GitHub is asked too often.** GitHub answers its update address only 60 times an hour per internet connection, and every Paragon app and plug-in on the computer (and PR7-U, which asks for all of them at once) counts against the same 60, so the check stopped at "GitHub answered 403 (asked too often)". When GitHub's API says no, the newest release is now read from GitHub's web pages instead (its page, its files list, and every newer version's notes from its CHANGELOG.md), which that limit doesn't cover (`Updates.cpp`, the family's copy).

PR7-I 0.7.9, for recording the lists on a real guitar:

- **Each note is cut at its own pick.** The importer used to cut every note at one offset from the grid, which is
  right for a render but loses the pick of any note a person plays more than 30 ms early. Now every note is found
  where it was played, within 0.4 s of the grid, and the row's message says how the timing varied. Renders import
  as before.
- **SAVE PLAYER GUIDES** on the RENDERS page: for each sustain and palm-mute list, a click track with a three-beat
  count-in before every note (higher clicks when a new fret, dynamic or degree starts; a low tick to stop the string)
  and a cue sheet of every note (CSV). About 1.5 GB for all 14 lists.

## 0.5.0

PR7-A's own (the same updater as the PR7-S studio's 0.296.0-0.299.1, shared by the family):

- **CHECK FOR UPDATES** in SETTINGS > ABOUT. It asks GitHub for PR7-A's releases on a background thread (PR7-A plays on
  meanwhile) and says UP TO DATE, or "x.y.z IS READY" with the notes of every newer version and three choices:
  - **UPDATE** downloads the Windows zip (a progress bar, with CANCEL), unpacks it, and starts a small helper that
    waits for your DAW to close, then copies the new `Paragon PR7-A.vst3` over the old one. A plug-in can't replace
    itself while the DAW has it loaded (Windows locks the file), so the box says "THE UPDATE INSTALLS WHEN YOU CLOSE
    <your DAW>". Nothing restarts by itself. The next time PR7-A opens it says "UPDATED TO x.y.z" once.
  - **DOWNLOAD ONLY** saves the zip in `Documents\Paragon\Paragon PR7-A\Updates`, to install by hand.
  - **LATER** closes the box.
- **If your VST3 folder needs admin rights** (`C:\Program Files\Common Files\VST3` usually does), PR7-A can't copy
  itself there. It says so and opens the folder with the new version, so you can copy it in by hand with the DAW
  closed. Windows asks for permission.
- **A quiet check** when PR7-A's window opens, at most once a day. It only lights CHECK FOR UPDATES ("UPDATE READY")
  and puts a dot on the SETTINGS tab; nothing pops up. **CHECK ONCE A DAY** beside the key turns it off. The setting
  is saved on this computer, in PR7-A's settings file.
- A download that fails, stops short or is cancelled is deleted. The helper writes what it did to `update log.txt`
  in the Updates folder.

## 0.4.4

PR7-I 0.7.7:

- **A guitar folder loads however its zips were unzipped.** Windows' "Extract All" puts each zip into a new folder
  named after it, so a guitar sent in parts landed one folder too deep, and choosing the folder above loaded nothing.
  PR7-A now looks up to three folders down for `Sustain`, `Mute`, `Release` and `FretNoise` and joins the pieces. If
  the same take is in two places, the one nearest the top wins. Choosing the `Sustain` folder itself also works.

## 0.4.3

PR7-I 0.7.3 to 0.7.6 (the engine is shared; PR7-A's body and look are unchanged):

- **Picks land when the reference's do** (5.4 ms after the note-on, whatever how each take was cut): palm mutes and
  power chords had landed up to 17 ms late. **Never the same recording twice running on a string.** **RELEASE 40 ms**
  by default (was 80, the reference's damping), and the release noises follow how long a note was held.
- **The sustain v2 lists:** each note's 2 downs, then its 2 ups, so the render keeps both takes of every stroke (the
  first lists alternated strokes and left one). Render them through Rogue and import them as before.
- **Unpitched release noises on every note let go 51 ms to 1.17 s after it started**, as the reference's settings
  say; the unpitched list's render now imports (it had been refused). SCRAPES is 100% by default.
- **Short notes ring on about 0.15 s after the note-off, then stop**; longer notes damp at once (as the reference).
- **Up to 8 different sustains a stroke load from a guitar folder** (only 2 before), for folders converted from
  another sample library: the right-hand guitar sent for PR7-A has 3 a stroke. Your rendered folders play as before.

Older projects and presets keep their own RELEASE and SCRAPES; only ones still at the old defaults (80 ms, 12%) move
to the new ones.

## 0.4.2

**A new body, and the guitar a little smaller so more of it shows.**

- **The body is new**: traced off the 7-string you picked, with its long pointed upper horn, the short hooked lower horn
  and the angular back end, so PR7-A no longer looks like a bass beside PR7-I. Only the outline is used, no maker's name
  or logo; PR7-A stays headless.
- **Sharp horn tips**: the trace keeps the points (the strap button and jack are cut off along the edge instead of
  rounding every corner), smoothed just 1.5 mm.
- **85% size** (you chose it from the mock-ups): more of the body shows beside the neck. The nut stays where it was; the
  frets sit a little closer together than in PR7-I, and notes still light on the right ones.

## 0.4.1

PR7-I 0.7.1's changes.

- **Power chords now go on the forced string.** With a force-string keyswitch held on the low A, an E5 (the E key with
  power chords on) was played on the open E string instead of at the 7th fret of the low A. A power chord is one key, so
  now its root goes on the forced string and the fifth and octave are fretted from there, as on the reference. Ordinary
  chords are unchanged.
- **The A/B suite** (`tools/ab-suite`): one 6-minute MIDI file to render through the reference guitar (Rogue for PR7-A)
  and through PR7-A, then compared section by section to find what still differs.

## 0.4.0

PR7-I 0.7.0's changes: **two finishes for the rack, OBSIDIAN and AURORA**, your choice, as the other PR7s have them.
SETTINGS > FINISH has the two buttons.

- **OBSIDIAN** is the pearl black rack you've had since 0.2.0, and the default. Every page looks the same as 0.3.4's
  (apart from the grain fix below, and the new FINISH card on SETTINGS).
- **AURORA** is a pearl white rack. It's drawn **10% less bright than full white** (pure white becomes 230 out of 255),
  the same softer white the other PR7s settled on, so it doesn't glare against the dark guitar page. The lettering,
  the keys and knobs, their neon rings and the orange screens keep their own colours.
- On both, the keys and knobs are black in neon pink-to-orange rings.
- **What happens to an old setting:** PR7-A had three finishes in its settings file but no button to choose one, and
  the rack was always pearl black. If that file says Pearl White, Pearl Black, or nothing at all, PR7-A opens in
  Obsidian. If it says White + Neon, it opens in Aurora. The choice is saved on this computer, so every PR7-A you open
  uses it (PR7-A keeps its own setting, apart from PR7-I's).
- **One change from before:** until now the rack stayed pearl black whatever the finish was. It now follows your
  choice. If you prefer it always black, stay on Obsidian (nothing changes) and tell me.
- Also fixed: unless a finish had been saved (and there was no button to save one), the black rack's fine pearl grain
  was the white finish's speckle. It's now always the one for the finish shown. The difference is tiny (a couple of
  brightness steps out of 255 on the grain), but it's why the rack can look very slightly different from 0.3.4.
- The sound, your presets and your imported takes are unchanged.

## 0.3.4

PR7-I 0.6.4's change.

- When it imports a render, PR7-A leaves out takes that are copies of one it already has. It counted two takes as copies
  when they were **99% alike**; now it takes **99.9%**. On PR7-I's Jupiter imports the thin strings kept far fewer
  different palm mutes than the thick ones, and the reference's most alike *different* takes measured 98.8%, right under
  the old line: some real, different takes were likely being thrown away. Real copies (100% alike) are still left out.
- Import your Rogue renders with this version or later, so they keep every different take.

## 0.3.3

PR7-I 0.6.3's changes, with PR7-A's own body.

- **The full-size guitar is back**, as it was in 0.1: the neck across the whole window, the headless body's long horns
  big beside it.
- **HIDE RACK** (bottom right of the GUITAR page): slides the rack away so the whole guitar shows; **SHOW RACK** brings it
  back when you want to change a setting. The button sits where the rack never covers it.
- PR7-A **remembers the rack hidden or shown with your project**. Presets don't change it, and projects saved before this
  version open with the rack shown.

## 0.3.2

**As PR7-I 0.6.2: new palm-mute lists ("v2") that capture more different palm mutes, and re-imports that clear old takes.**

- **The v2 lists** play each note's 8 down strokes in a row, then its 8 ups. The first lists alternated down, up, and your guitar instrument only rotates through about 4 palm mutes per stroke when strokes alternate; when a stroke repeats it plays them all. They're named "PR7-A Mute v2 - String 7 (low A)" and so on, about 53 minutes per string, the same settings as before. Renders of the first palm-mute lists won't import correctly: render the v2 lists through Rogue.
- **Re-importing a string now clears its old takes first**, so earlier ones can't stay behind and play as if they were new.
- Sustain lists, the sound and your presets are unchanged.

## 0.3.1

**As PR7-I 0.6.1: the palm-mute rows say what's really there, and a palm mute check for the thin strings.**

- **The rows no longer say "N of 2000 takes".** Each palm-mute list renders 8 takes of every stroke, more than your guitar instrument has, and the importer leaves out exact copies. The rows now say, for example, "494 different takes (the other 1506 notes rendered were copies of these, left out)". Everything imported was loading all along.
- **The palm mute check** (`PR7-A Palm Mute Check.mid`, about 4.3 minutes): five palm-muted notes from the high E down to the low A, 16 downs and 16 ups each, to show how many different palm mutes Rogue has on the thin strings.
- Nothing about the sound changed.

## 0.3.0

**The noises, as PR7-I 0.6.0: release noises, scrapes and fret noise, from your guitar instrument.** Everything works exactly as in PR7-I's new version, with PR7-A's own list names.

- **Releases:** on every note-off of a sustained note, the finger leaving the string at that note's pitch. A touch louder for harder notes; full for notes held up to a second, fading after, gone at 2 seconds; none for palm mutes.
- **Power chords** get their own release, one per chord (each string's own if those aren't imported yet).
- **Scrapes:** now and then an unpitched scrape is mixed in, about 1 release in 8, never twice in a row.
- **Fret noise on F#0**, its recordings in turn, velocity setting how loud.
- **The rack's new NOISES page:** RELEASE NOISE, SCRAPES and FRET NOISE, and a screen of what's imported. They're on by default at their rendered level.
- **RENDERS has a NOISES tab** with a row per noise list (PR7-A's own: "PR7-A Release - String 7 (low A)" and so on). Render them through Rogue the way PR7-I's go through Jupiter, then import each into PR7-A's guitar folder. The importer refuses renders made the wrong way, or dropped on the wrong string's row.
- **What's a guess:** where between 1 and 2 seconds of holding the releases stop. How it sounds next to the original is for your ears.

## 0.2.0

**The GUITAR page rebuilt, as PR7-I 0.5.0: a family rack unit across the top, a smaller guitar.** Everything is the same as PR7-I's new page except the guitar's shape.

- **The rack.** All of the page's controls now sit on one rack unit across the top, built from the same parts as PR7-G's units: the black pearl chassis with the red glow, the PARAGON PR7-A badge, stamped lettering, orange LED screens, big knobs with their values on small screens, and small keys with neon stripes.
- **Two pages**, switched by the PAGE keys under the badge:
  - **PLAYING:** TONE, BITE, ATTACK, TRANSPOSE, VEL > VOL, RELEASE, POLY WINDOW and VARIATION.
  - **FRETTING:** PICKING MODE, FRETTING MODE and PERFORMANCE; FORCE STRING and HAND POSITION; CAPO, HAND SPAN, HAND RESET and MONO (drag up or down to change one, click MONO, double-click for the default).
- **On both pages:** the screen (the key map, what's latched with its keyswitch, and the last note), the KEY MAP and VARIATION keys, and OUTPUT (an LED meter, LEVEL, OUTPUT; the status light goes out while bypassed).
- **NOW PLAYING is gone.** The rack's screen shows the same things.
- **The headless guitar is a third smaller and lower**, re-rendered with the camera pulled back so the grid floor still fills the window. More of the body and the string clamp past the nut now show. It has no headstock, so PR7-I's new headstock and its PARAGON lettering aren't on this one.
- **Nothing about the sound changed.** Presets, projects and imported renders work as before.

## 0.1.2

**Smoother body edges** (as PR7-I 0.4.7). The headless body's outline is one smooth curve now: the long horn sweeps without little corners, the tips round off as a real body's do, and the straight runs are straight.

- **Why it wasn't smooth:** the trace was about 100 short straight lines, with some raggedness from the photo. It's now resampled and gently smoothed when the guitar is built.

## 0.1.1

**A clean join where the body meets the neck** (as PR7-I 0.4.6). The body's glowing edge met the neck at a slant; now the long horn curves straight down onto the neck at the 17th fret, and the edge runs parallel to the fretboard.

- **Why it slanted:** the trace followed the neck in your photo, which leans slightly and has fanned frets. So beside our straight neck, the body's edge ran at a shallow angle over several frets.
- **Now** along the neck, the body follows our own neck's edge, tucked just under the fretboard.

## 0.1.0

**Paragon PR7-A: your second guitar instrument.** Everything works exactly as PR7-I 0.4.4 does: the same page,
controls, engine, render lists and importing. Only the guitar is different, so the two don't look like the same
plugin.

- **The guitar:** a headless 7-string, traced from your photo with no maker's name or logo, in the same Tron look:
  gloss black with a neon edge, its long swept horn reaching up over the high frets, and a string clamp where a
  headstock would be.
- **Its own plugin:** it's called Paragon PR7-A, with its own plugin code, so it installs beside PR7-I. It has its own
  logo ("PR7-A"), presets folder, settings and guitar folder.
- **Its own takes:** the render lists are named "PR7-A ...". Render them through the guitar you want here (your
  other guitar instrument) and import them on the RENDERS page, as in PR7-I.
- **Readable over the guitar:** this body's long horn runs right through the knob row, so every floating control now
  sits on a soft dark backing. The guitar shows through, but its glowing edge can't cut across a label. PR7-I gets the
  same, so the two pages stay identical.
- **What's carried over:** everything up to PR7-I 0.4.4, including palm mutes, round-robins in turn, notes landing
  on time and the darker page.
