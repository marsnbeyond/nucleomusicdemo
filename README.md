# nucleomusicdemo
A three-voice chiptune synthesizer on an STM32 Nucleo-L476RG, streamed live to a laptop over USB. Firmware in C generates audio in real time on the microcontroller. A Python script on the laptop plays it and records it to a WAV file.

## What is this?
A timer interrupt fires about 48,000 times per second. Each time, the code mixes two triangle-wave voices (melody, bass) and one drum voice (kick, snare, hi-hat) into a single 8-bit sample. The [demo.wav] is a 36-second recording of the board's output: a Twinkle Twinkle arrangement. Each voice is limited to around -39 to +39 of the -127,+127 output range, so three voices add up to at most (-117,+117) and cannot clip. A hardware timer (TIM2) runs from the 80 MHz system clock, which comes from the internal oscillator through the PLL. It counts 1,667 cycles per sample, giving a 47,990 Hz sample rate. Samples go into a 256-byte ring buffer, then out USART2 at 921,600 baud. The ST-LINK chip forwards them over USB as a virtual COM port, and play.py plays and saves them.

## Problems + Fixes
**Screeching tones when testing the volume of the frequency**: 
_Cause:_ The wave shape was computed from only the top 8 bits of the phase counter, so each cycle had just 256 positions. That coarse staircase repeats at a note-dependent rate and produces the extra tones.
_Fix:_ take 16 bits of phase to shape the wave and reduce to 8 bits only for the final output.

**Melody coming out choppy:**
_Cause:_ The clock set for the melody was set to play without any fading between notes, so when the frequency block ended, it abruptly ended and played the next.
_Fix:_ Building an if-statement that checks the volume of the note, then slowly subtracts it by 3 until it gave the old NES-style fade out.


## What's Next

A command protocol over UART so a laptop app can edit the song live. It can be built in the idea of Mario Paint or Chrome Music Lab, as this is simply a demo. 
