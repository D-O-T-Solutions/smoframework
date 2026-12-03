#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
# SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
"""Exercise the actual TCP fixture binary and legacy little-endian wire bytes."""

import argparse
from contextlib import contextmanager
import json
import os
import queue
import socket
import struct
import subprocess
import threading
import unittest


VERSION = b"\x01\x00\x00\x00\x00"
CLOSE = b"\x01\x4f\x4d\x53\x00\x00\x00\x00\x02\x00\x00"
PAYLOADS = (b"", b"SMO native TCP fixture", b"\x00\xff\x01\x7f\x80", bytes(range(256)) * 16)


def receive_exact(connection, length):
    data = bytearray()
    while len(data) < length:
        part = connection.recv(length - len(data))
        if not part:
            raise AssertionError(f"early EOF after {len(data)} of {length} bytes")
        data.extend(part)
    return bytes(data)


def frame(payload, flags=0, channel=0):
    return struct.pack("<IIBH", 0x534D4F01, len(payload), flags, channel) + payload


def fragmented_send(connection, data):
    # Separate writes exercise stream semantics without timing-sensitive sleeps.
    for part in (data[:1], data[1:4], data[4:]):
        if part:
            connection.sendall(part)


class TcpPortabilityTests(unittest.TestCase):
    binary = ""

    @contextmanager
    def driver(self, *arguments):
        process = subprocess.Popen(
            [self.binary, *arguments], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
            text=True, encoding="utf-8",
        )
        lines = queue.Queue()

        def collect_lines():
            for line in process.stdout:
                lines.put(line)
            lines.put(None)

        reader = threading.Thread(target=collect_lines, daemon=True)
        reader.start()
        try:
            yield process, lines
        finally:
            if process.poll() is None:
                process.kill()
            process.wait(timeout=5)
            reader.join(timeout=5)
            process.stdout.close()
            process.stderr.close()

    def next_document(self, lines):
        try:
            line = lines.get(timeout=5)
        except queue.Empty:
            self.fail("driver did not produce its expected JSON line within five seconds")
        self.assertIsNotNone(line, "driver exited before its expected JSON line")
        return json.loads(line)

    def completed(self, process, lines):
        process.wait(timeout=10)
        self.assertEqual(process.returncode, 0, process.stderr.read())
        document = self.next_document(lines)
        self.assertEqual(document, {"status": "passed", "payloads": 4})

    def server_ready(self, lines, fields):
        document = self.next_document(lines)
        self.assertEqual(document["status"], "ready")
        self.assertEqual(document["mode"], "fields" if fields else "frames")
        self.assertGreater(document["port"], 0)
        self.assertLessEqual(document["port"], 65535)
        return document["port"]

    def test_real_transport_loopback_and_golden_fixtures(self):
        result = subprocess.run([self.binary], capture_output=True, text=True, timeout=20, encoding="utf-8")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout), {"status": "passed", "payloads": 4})

    def test_raw_peer_observes_server_version_frames_channel_and_close(self):
        with self.driver("--server") as (process, lines):
            port = self.server_ready(lines, False)
            with socket.create_connection(("127.0.0.1", port), timeout=5) as connection:
                fragmented_send(connection, VERSION)
                self.assertEqual(receive_exact(connection, 5), VERSION)
                for index, payload in enumerate(PAYLOADS):
                    wire = frame(payload, flags=4, channel=0x1234) if index == 2 else frame(payload)
                    fragmented_send(connection, wire)
                    self.assertEqual(receive_exact(connection, 11), frame(payload)[:11])
                    self.assertEqual(receive_exact(connection, len(payload)), payload)
                fragmented_send(connection, CLOSE)
                self.assertEqual(connection.recv(1), b"")
            self.completed(process, lines)

    def test_raw_peer_observes_client_version_and_exact_framed_payloads(self):
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
            listener.bind(("127.0.0.1", 0))
            listener.listen(1)
            listener.settimeout(5)
            with self.driver("--client", "--port", str(listener.getsockname()[1])) as (process, lines):
                connection, _ = listener.accept()
                with connection:
                    connection.settimeout(5)
                    self.assertEqual(receive_exact(connection, 5), VERSION)
                    fragmented_send(connection, VERSION)
                    for payload in PAYLOADS:
                        self.assertEqual(receive_exact(connection, 11), frame(payload)[:11])
                        self.assertEqual(receive_exact(connection, len(payload)), payload)
                        fragmented_send(connection, frame(payload))
                    self.assertEqual(receive_exact(connection, 11), CLOSE)
                    self.assertEqual(connection.recv(1), b"")
                self.completed(process, lines)

    def test_raw_peer_observes_server_big_endian_field_prefixes(self):
        with self.driver("--server", "--fields") as (process, lines):
            port = self.server_ready(lines, True)
            with socket.create_connection(("127.0.0.1", port), timeout=5) as connection:
                fragmented_send(connection, VERSION)
                self.assertEqual(receive_exact(connection, 5), VERSION)
                for payload in PAYLOADS:
                    prefix = struct.pack(">H", len(payload))
                    fragmented_send(connection, prefix + payload)
                    self.assertEqual(receive_exact(connection, 2), prefix)
                    self.assertEqual(receive_exact(connection, len(payload)), payload)
                connection.sendall(CLOSE)
                self.assertEqual(connection.recv(1), b"")
            self.completed(process, lines)

    def test_raw_peer_observes_client_big_endian_field_prefixes(self):
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
            listener.bind(("127.0.0.1", 0))
            listener.listen(1)
            listener.settimeout(5)
            with self.driver("--client", "--fields", "--port", str(listener.getsockname()[1])) as (process, lines):
                connection, _ = listener.accept()
                with connection:
                    connection.settimeout(5)
                    self.assertEqual(receive_exact(connection, 5), VERSION)
                    connection.sendall(VERSION)
                    for payload in PAYLOADS:
                        prefix = struct.pack(">H", len(payload))
                        self.assertEqual(receive_exact(connection, 2), prefix)
                        self.assertEqual(receive_exact(connection, len(payload)), payload)
                        fragmented_send(connection, prefix + payload)
                    self.assertEqual(receive_exact(connection, 11), CLOSE)
                    self.assertEqual(connection.recv(1), b"")
                self.completed(process, lines)

    def test_two_native_roles_use_the_same_binary(self):
        with self.driver("--server") as (server, lines):
            port = self.server_ready(lines, False)
            client = subprocess.run(
                [self.binary, "--client", "--port", str(port)], capture_output=True,
                text=True, timeout=15, encoding="utf-8",
            )
            self.assertEqual(client.returncode, 0, client.stderr)
            self.assertEqual(json.loads(client.stdout), {"status": "passed", "payloads": 4})
            self.completed(server, lines)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", required=True)
    arguments = parser.parse_args()
    TcpPortabilityTests.binary = os.path.abspath(arguments.binary)
    unittest.main(argv=[__file__])
