#!/usr/bin/env python3
import sys
import threading
import serial

PORT = "/dev/ttyACM0"
BAUDRATE = 115200
TIMEOUT = 0.1

def reader_thread(ser, stop_event):
    """Read complete lines from UART and print them cleanly."""
    buf = b""
    while not stop_event.is_set():
        try:
            data = ser.read(ser.in_waiting or 1)
            if not data:
                continue
            buf += data

            # Split on '\n' and print complete lines
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                # strip trailing \r
                line = line.rstrip(b"\r")
                if not line:
                    continue
                try:
                    text = line.decode("utf-8", errors="replace")
                except Exception:
                    text = line.hex(" ")
                print(f"[RX] {text}")
        except serial.SerialException:
            print("[RX] Serial port closed.")
            break
        except Exception as e:
            print(f"[RX] Error: {e}")
            break

def main():
    try:
        ser = serial.Serial(PORT, BAUDRATE, timeout=TIMEOUT)
    except serial.SerialException as e:
        print(f"Failed to open {PORT}: {e}")
        sys.exit(1)

    print(f"Opened {PORT} at {BAUDRATE} baud. Type messages and press Enter to send. Ctrl+C to exit.")

    stop_event = threading.Event()
    t = threading.Thread(target=reader_thread, args=(ser, stop_event), daemon=True)
    t.start()

    try:
        while True:
            msg = input()
            if msg == "":
                continue
            payload = (msg + "\r\n").encode()
            ser.write(payload)
            print(f"[TX] {msg}")
    except KeyboardInterrupt:
        print("\nExiting...")
    finally:
        stop_event.set()
        ser.close()

if __name__ == "__main__":
    main()