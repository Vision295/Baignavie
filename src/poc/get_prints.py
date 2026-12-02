import json

import serial


def read_measurements(port="/dev/ttyACM0", baudrate=115200):
    with serial.Serial(port, baudrate, timeout=1) as ser:
        while True:
            try:
                data = json.loads(ser.readline().decode().strip())
                print(data)

            except (ValueError, KeyError):
                continue