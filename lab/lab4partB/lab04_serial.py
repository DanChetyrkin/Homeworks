"""Lab 4, B2 and B3: show what the board sends, and send each typed line to it.

A line goes out in one piece with no line ending, as the Serial Monitor of
VS Code does with the line ending None. Ctrl+C stops the program.
"""
import argparse
import sys
import threading
import time

import serial
import serial.tools.list_ports

ST_VENDOR_ID = 0x0483
TEXT_MAX = 20  # TEXT_MAX of lab4partBtask3.c


def find_port():
    for p in serial.tools.list_ports.comports():
        if p.vid == ST_VENDOR_ID:
            return p.device
    sys.exit("No ST-LINK serial port found. Is the board connected by USB?")


def show_received(port):
    while True:
        try:
            data = port.read(port.in_waiting or 1)
        except (serial.SerialException, OSError, TypeError):
            return  # the port was closed or the board was unplugged
        if data:
            sys.stdout.write(data.decode("ascii", "replace").replace("\r\n", "\n"))
            sys.stdout.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="for example COM7; default: the ST-LINK port")
    args = parser.parse_args()
    name = args.port or find_port()

    try:
        port = serial.Serial(name, 115200, timeout=0.2)
    except serial.SerialException as error:
        sys.exit(f"Cannot open {name}: {error}\n"
                 "Close the VS Code Serial Monitor tab (kill its terminal), then run again.")

    print(f"{name} is open. Press the black RESET button to see the number of points.")
    print(f"B3: type a text of at most {TEXT_MAX} characters and press Enter.\n")
    receiver = threading.Thread(target=show_received, args=(port,), daemon=True)
    receiver.start()
    try:
        for line in sys.stdin:
            text = line.rstrip("\r\n")
            if not text:
                continue
            if len(text) > TEXT_MAX or not text.isascii():
                print(f"Not sent: use at most {TEXT_MAX} English characters.")
                continue
            port.write(text.encode("ascii"))
        while receiver.is_alive():  # no keyboard input: only show
            time.sleep(0.2)
    except KeyboardInterrupt:
        pass
    finally:
        port.close()


if __name__ == "__main__":
    main()
