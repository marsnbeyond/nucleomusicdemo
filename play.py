import wave
import serial
import sounddevice as sd
import numpy as np

PORT = "COM8"
BAUD = 921600
RATE = 48000

ser = serial.Serial(PORT, BAUD)
ser.reset_input_buffer()

wav = wave.open("demo.wav","wb")
wav.setnchannels(1)
wav.setsampwidth(1)
wav.setframerate(RATE)
try:
    with sd.OutputStream(samplerate = RATE, channels = 1,
                        dtype = "float32", latency = "high",
                        ) as speaker:
        while True:
            raw = ser.read(512)
            wav.writeframes(raw)
            numbers = np.frombuffer(raw, dtype = np.uint8).astype(np.float32)
            sound = (numbers - 128) / 128
            speaker.write(sound.reshape(-1,1))
            if ser.in_waiting > 16384:
                ser.reset_input_buffer()
finally:
    wav.close()