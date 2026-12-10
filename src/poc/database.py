import json
import os
import sqlite3
from datetime import datetime
# import serial

import pandas as pd

DB_NAME = "../../sensors.db"
PORT = "/dev/ttyACM0"
BAUDRATE = 115200

def init_db():
    with sqlite3.connect(DB_NAME) as conn:
        conn.execute("""
            CREATE TABLE IF NOT EXISTS measurements (
                timestamp TEXT,
                spo2 REAL,
                heart_rate REAL,
                pressure REAL,
                accel_x REAL,
                accel_y REAL,
                accel_z REAL
            )
        """)

def delete_db():
    if os.path.exists(DB_NAME):
        os.remove(DB_NAME)
        print("Database deleted.")
    else:
        print("Database does not exist.")

def save_measurement(data, real_measurements:bool=False):
    if real_measurements:
        print("Waiting for real measurement...")
        try:
            with serial.Serial(PORT, BAUDRATE, timeout=1) as ser:
                data = json.loads(ser.readline().decode().strip())

        except (ValueError, KeyError, serial.SerialException) as e:
            print(f"Serial error: {e}")
            return

    with sqlite3.connect(DB_NAME) as conn:
        conn.execute("""
            INSERT INTO measurements VALUES (?, ?, ?, ?, ?, ?, ?)
        """, (
            datetime.now().isoformat(),
            data["spo2"],
            data["heart_rate"],
            data["pressure"],
            data["accel_x"],
            data["accel_y"],
            data["accel_z"]
        ))

def get_measurements():
    with sqlite3.connect(DB_NAME) as conn:
        return pd.read_sql_query(
            "SELECT * FROM measurements ORDER BY timestamp",
            conn,
            parse_dates=["timestamp"]
        )
