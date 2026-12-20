import time
import serial

with serial.Serial("COM6", 115200) as uart:
    try:
        while True:
            uart.write(b"\xff")
            uart.flush()
            print("sent 0xFF")
            time.sleep(1)
    except KeyboardInterrupt:
        pass
