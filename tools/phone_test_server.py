"""A pretend Tumon phone app for tests, using only the Python standard library (docs/phone-protocol.md).

It listens on this computer only and sends the test picture of rtsp_test_server.py (white left half, black right
half, 128x64 H.264) ten times a second to a laptop that gives the right code.

    python tools/phone_test_server.py [port] [code]      # defaults: 47810 and 123456

Then choose "Phone camera" in Tumon with the address 127.0.0.1 and the code, or run
    set TUMON_PHONE_CODE=123456 && tumon_feeder.exe --phone 127.0.0.1
"""

import socket
import struct
import sys
import threading
import time

from rtsp_test_server import PPS, SPS, WIDTH, HEIGHT, idr

MAGIC = b"TUMONPH1"
CONFIG, KEY = 1, 2


def packet(flags, micros, payload):
    return struct.pack("!IBQ", len(payload), flags, micros) + payload


def read_exactly(connection, size):
    data = b""
    while len(data) < size:
        part = connection.recv(size - len(data))
        if not part:
            return None
        data += part
    return data


def serve(connection, code, busy):
    with connection:
        hello = read_exactly(connection, 16)
        if not hello or hello[:8] != MAGIC or hello[8] != 1 or hello[9] != 6:
            return
        if busy.locked():
            connection.sendall(MAGIC + bytes([2, 0]) + struct.pack("!HH", WIDTH, HEIGHT))
            return
        if hello[10:16] != code:
            print("wrong code")
            connection.sendall(MAGIC + bytes([1, 0]) + struct.pack("!HH", WIDTH, HEIGHT))
            return
        with busy:
            print("laptop connected")
            connection.sendall(MAGIC + bytes([0, 0]) + struct.pack("!HH", WIDTH, HEIGHT))
            start_code = b"\x00\x00\x00\x01"
            try:
                connection.sendall(packet(CONFIG, 0, start_code + SPS + start_code + PPS))
                number = 0
                while True:
                    connection.sendall(packet(KEY, number * 100000, start_code + idr(number)))
                    number += 1
                    time.sleep(0.1)
            except OSError:
                print("laptop gone")


def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 47810
    code = (sys.argv[2] if len(sys.argv) > 2 else "123456").encode()
    busy = threading.Lock()
    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(("127.0.0.1", port))
    server.listen(4)
    print(f"pretend phone on 127.0.0.1:{port}, code {code.decode()}")
    while True:
        connection, _ = server.accept()
        threading.Thread(target=serve, args=(connection, code, busy), daemon=True).start()


if __name__ == "__main__":
    main()
