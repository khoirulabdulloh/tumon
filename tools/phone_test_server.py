"""A pretend Tumon phone app for tests, using only the Python standard library (docs/phone-protocol.md).

It listens on this computer only and sends the test picture of rtsp_test_server.py (white left half, black right
half, 128x64 H.264) ten times a second to a laptop that gives the right code. Like the real app (protocol version 2)
everything goes inside TLS with a self-signed certificate. The certificate is made once with the openssl command
(Git for Windows has one) and kept in the temporary folder, so Tumon's remembered phone stays the same between runs;
delete that folder to pretend the phone changed.

    python tools/phone_test_server.py [port] [code]      # defaults: 47810 and 123456

Then choose "Phone camera" in Tumon with the address 127.0.0.1 and the code, or run
    set TUMON_PHONE_CODE=123456 && tumon_feeder.exe --phone 127.0.0.1
"""

import hashlib
import os
import socket
import ssl
import struct
import subprocess
import sys
import tempfile
import threading
import time

from rtsp_test_server import PPS, SPS, WIDTH, HEIGHT, idr

MAGIC = b"TUMONPH1"
VERSION = 2
CONFIG, KEY = 1, 2
CERT_DIR = os.path.join(tempfile.gettempdir(), "tumon-phone-test")


def tls_context():
    """A TLS server context with the pretend phone's certificate, made the first time."""
    key = os.path.join(CERT_DIR, "key.pem")
    cert = os.path.join(CERT_DIR, "cert.pem")
    if not (os.path.exists(key) and os.path.exists(cert)):
        os.makedirs(CERT_DIR, exist_ok=True)
        subprocess.run(["openssl", "req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1",
                        "-nodes", "-keyout", key, "-out", cert, "-days", "3650", "-subj", "/CN=Tumon test phone"],
                       check=True, capture_output=True)
    with open(cert) as f:
        der = ssl.PEM_cert_to_DER_cert(f.read())
    print("certificate fingerprint (SHA-256):", hashlib.sha256(der).hexdigest())
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.load_cert_chain(cert, key)
    return context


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


def serve(context, raw, code, busy):
    try:
        raw.settimeout(5)
        connection = context.wrap_socket(raw, server_side=True)
    except (OSError, ssl.SSLError) as error:
        print("TLS handshake failed:", error)
        raw.close()
        return
    with connection:
        hello = read_exactly(connection, 16)
        if not hello or hello[:8] != MAGIC or hello[8] != VERSION or hello[9] != 6:
            return
        if busy.locked():
            connection.sendall(MAGIC + bytes([2, 0]) + struct.pack("!HH", WIDTH, HEIGHT))
            return
        if hello[10:16] != code:
            print("wrong code")
            connection.sendall(MAGIC + bytes([1, 0]) + struct.pack("!HH", WIDTH, HEIGHT))
            return
        with busy:
            connection.settimeout(None)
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
    context = tls_context()
    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(("127.0.0.1", port))
    server.listen(4)
    print(f"pretend phone on 127.0.0.1:{port}, code {code.decode()}")
    while True:
        connection, _ = server.accept()
        threading.Thread(target=serve, args=(context, connection, code, busy), daemon=True).start()


if __name__ == "__main__":
    main()
