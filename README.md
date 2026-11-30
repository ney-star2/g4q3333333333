# Boom Bap Console

Put it on **every channel** (drums, sample, bass, vocals). Two independent parts, each with an on/off:

- **Console**: soft desk saturation, a little warm tilt and per-channel "tolerances" (tiny level, tone and crosstalk differences that are different on every channel, chosen by the Channel number). A new copy picks a random channel number.
- **Room**: one tiny shared space far below the level where it sounds like reverb. *On the track* adds it in place; *On a send bus* outputs only the room, for one bus that every channel sends to (then turn Room off on the individual channels so only the bus makes the room).

Zero latency, about 1 % of one core per instance (VST3, Windows and macOS).

- Build: push to GitHub. The Actions tab builds the plugin; download the artifact at the bottom of the finished run, unzip it and copy the `.vst3` folder to `C:\Program Files\Common Files\VST3` (Windows).
- Tests (`Tests/`) check the behaviour on synthetic signals; judge the sound by A/B on a real mix.
