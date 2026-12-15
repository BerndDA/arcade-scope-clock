# MIDI on the SID

Plays MIDI files on one SID as they come in, up to 16 channels on three voices. The [SID bridge](../../sid-bridge/README.md#midi-over-bluetooth) runs it behind Bluetooth. Plain C, float only.

```sh
make check                              # host test: arranger, file reader, Bluetooth packets
make wav MID=song.mid OUT=song.wav      # how it will sound, on a reSID (needs `make vice` in ../../sid-bridge once)
```

`make wav` also counts how many of the file's notes are heard on some voice near their time.

- [midi_sid.c](midi_sid.c): the arranger. Every 5 ms it decides what the voices play:
  - **Voice 1, the melody:** the channel that looks most like one (high, loud, one note at a time, a lead or wind instrument). It keeps the voice through short rests.
  - **Voice 2, the harmony:** up to four of the remaining notes as an arpeggio, 20 ms each.
  - **Voice 3, the bass** (a bass instrument, or the lowest note if it is low), **and the drums** of channel 10, which interrupt it. Hi-hats leave a bass note its start.
  - Only a new note starts an envelope. Each voice is silenced 35 ms before its next note, against the SID's ADSR bug; that is why everything is heard 40 ms late.
  - The 128 General MIDI instruments are 16 sounds, one per group, and a few of their own (`group_patch`, `patch_of`). Velocity and volume set the sustain level only, as a SID voice has no volume. Pitch bend (with its range), vibrato (mod wheel) and the pedal work. The filter isn't used.
- [midi_ble.c](midi_ble.c): Bluetooth LE MIDI packets. Plays the messages at the sender's distances, 30 ms after the fastest packets, so the radio's jitter isn't heard.
- [smf.c](smf.c): reads `.mid` files (host only).
