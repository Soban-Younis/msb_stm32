#!/usr/bin/env python3
"""
Host programmer for Minimal Secure Bootloader (STM32L452RE).
"""

import argparse
import os
import struct
import sys
import threading
import time

try:
    import serial
except ImportError:
    print("Missing pyserial. Install with: sudo apt install python3-serial", file=sys.stderr)
    sys.exit(1)

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import boot_protocol as proto

DEFAULT_PORT = "/dev/ttyACM0"
DEFAULT_BAUD = 115200
ACK_TIMEOUT = 0.5
RETRIES = 3
DATA_CHUNK = 248
BEGIN_TIMEOUT = 10.0


class BootloaderClient:
    def __init__(self, port: str, baud: int = DEFAULT_BAUD, verbose: bool = False):
        self.ser = serial.Serial(port, baud, timeout=0.05)
        self.seq = 0
        self.verbose = verbose
        self.rx_lock = threading.Lock()
        self.pending_cmd = None
        self.pending_seq = None
        self.response_event = threading.Event()
        self.response_cmd = None
        self.response_seq = None
        self.response_payload = b""
        self.stop_rx = threading.Event()
        self.rx_thread = threading.Thread(target=self._rx_worker, daemon=True)
        self.rx_thread.start()

    def close(self):
        self.stop_rx.set()
        try:
            self.rx_thread.join(timeout=1.0)
        except Exception:
            pass
        try:
            self.ser.close()
        except Exception:
            pass

    def _next_seq(self) -> int:
        self.seq = (self.seq + 1) & 0xFF
        return self.seq

    def _emit_log_line(self, line: bytes):
        text = line.decode("utf-8", errors="replace").rstrip("\r")
        if text.strip():
            print(f"[LOG] {text}")

    def _rx_worker(self):
        raw_buf = bytearray()
        text_buf = bytearray()

        while not self.stop_rx.is_set():
            try:
                data = self.ser.read(self.ser.in_waiting or 1)
            except serial.SerialException:
                break
            if not data:
                continue

            raw_buf.extend(data)

            while True:
                idx = raw_buf.find(b"\xAA\x55")

                if idx < 0:
                    # Hold back a trailing 0xAA in case 0x55 arrives next read.
                    if raw_buf and raw_buf[-1] == proto.SOF1:
                        text_buf.extend(raw_buf[:-1])
                        del raw_buf[:-1]
                    else:
                        text_buf.extend(raw_buf)
                        raw_buf.clear()
                    while b"\n" in text_buf:
                        nl = text_buf.index(b"\n")
                        line = bytes(text_buf[:nl])
                        del text_buf[:nl + 1]
                        self._emit_log_line(line)
                    break

                if idx > 0:
                    text_buf.extend(raw_buf[:idx])
                    del raw_buf[:idx]
                    while b"\n" in text_buf:
                        nl = text_buf.index(b"\n")
                        line = bytes(text_buf[:nl])
                        del text_buf[:nl + 1]
                        self._emit_log_line(line)

                if len(raw_buf) < proto.FRAME_HDR_SIZE + proto.CRC_SIZE:
                    break

                cmd = raw_buf[2]
                length = raw_buf[3] | (raw_buf[4] << 8)
                seq = raw_buf[5]

                if length > proto.MAX_PAYLOAD:
                    del raw_buf[:1]
                    continue

                total = proto.FRAME_HDR_SIZE + length + proto.CRC_SIZE
                if len(raw_buf) < total:
                    break

                body = bytes(raw_buf[2:proto.FRAME_HDR_SIZE + length])
                rx_crc = struct.unpack_from("<I", raw_buf, proto.FRAME_HDR_SIZE + length)[0]
                if rx_crc != proto.crc32_bytes(body):
                    del raw_buf[:1]
                    continue

                payload = bytes(raw_buf[proto.FRAME_HDR_SIZE:proto.FRAME_HDR_SIZE + length])
                del raw_buf[:total]
                self._handle_frame(cmd, seq, payload)

    def _handle_frame(self, cmd: int, seq: int, payload: bytes):
        with self.rx_lock:
            if self.pending_cmd is None:
                if self.verbose:
                    print(f"[RX unsolicited] cmd=0x{cmd:02X} seq=0x{seq:02X} len={len(payload)}")
                return
            self.response_cmd = cmd
            self.response_seq = seq
            self.response_payload = payload
            self.response_event.set()

    def _send_and_wait(self, cmd: int, payload: bytes, retries: int = RETRIES,
                       timeout: float = ACK_TIMEOUT):
        for attempt in range(retries):
            seq = self._next_seq()
            frame = proto.encode_frame(cmd, seq, payload)

            with self.rx_lock:
                self.pending_cmd = cmd
                self.pending_seq = seq
                self.response_event.clear()
                self.response_cmd = None
                self.response_seq = None
                self.response_payload = b""

            self.ser.write(frame)

            if self.response_event.wait(timeout):
                with self.rx_lock:
                    rsp_cmd = self.response_cmd
                    rsp_seq = self.response_seq
                    rsp_payload = self.response_payload
                    self.pending_cmd = None
                    self.pending_seq = None

                if rsp_seq != seq:
                    continue

                if rsp_cmd == proto.RSP_ACK:
                    return True, rsp_payload, None
                elif rsp_cmd == proto.RSP_NAK:
                    err = rsp_payload[0] if rsp_payload else proto.ERR_BAD_CRC
                    return False, None, err
                else:
                    continue
            else:
                with self.rx_lock:
                    self.pending_cmd = None
                    self.pending_seq = None
                if self.verbose:
                    print(f"[WARN] timeout waiting for response (attempt {attempt+1}/{retries})")

        return False, None, proto.ERR_TIMEOUT

    def ping(self) -> bool:
        ok, _, err = self._send_and_wait(proto.CMD_PING, b"")
        print("PING: OK" if ok else f"PING: failed ({proto.error_name(err)})")
        return ok

    def info(self):
        ok, payload, err = self._send_and_wait(proto.CMD_INFO, b"")
        if not ok:
            print(f"INFO: failed ({proto.error_name(err)})")
            return False
        d = proto.unpack_info(payload)
        if not d:
            print("INFO: malformed payload")
            return False
        print(f"Protocol    : {d['proto_major']}.{d['proto_minor']}")
        print(f"Bootloader  : {d['bl_major']}.{d['bl_minor']}.{d['bl_patch']}")
        print(f"Active slot : {'B' if d['active_slot'] == 1 else 'A'}")
        print(f"Slot A size : {d['slot_a_size']} bytes")
        print(f"Slot B size : {d['slot_b_size']} bytes")
        print(f"Max payload : {d['max_payload']} bytes")
        return True

    def erase(self, slot: int) -> bool:
        ok, _, err = self._send_and_wait(proto.CMD_ERASE_SLOT, proto.pack_erase_slot(slot), timeout=BEGIN_TIMEOUT)
        print(f"ERASE slot {'B' if slot == 1 else 'A'}: " + ("OK" if ok else f"failed ({proto.error_name(err)})"))
        return ok

    def jump(self, slot: int) -> bool:
        ok, _, err = self._send_and_wait(proto.CMD_JUMP_TO_APP, proto.pack_jump(slot))
        print(f"JUMP slot {'B' if slot == 1 else 'A'}: " + ("OK" if ok else f"failed ({proto.error_name(err)})"))
        return ok

    def reboot(self) -> bool:
        ok, _, err = self._send_and_wait(proto.CMD_REBOOT, b"")
        print("REBOOT: OK" if ok else f"REBOOT: failed ({proto.error_name(err)})")
        return ok

    def flash(self, bin_path: str, slot: int, verify_only: bool = False) -> bool:
        if not os.path.isfile(bin_path):
            print(f"File not found: {bin_path}")
            return False

        with open(bin_path, "rb") as f:
            image = f.read()

        if len(image) == 0:
            print("Image is empty")
            return False

        image_crc = proto.crc32_bytes(image)
        size = len(image)
        print(f"Flashing {bin_path}: {size} bytes, crc32=0x{image_crc:08X}, slot={'B' if slot == 1 else 'A'}")

        payload = proto.pack_begin_download(slot, size, image_crc)
        ok, _, err = self._send_and_wait(proto.CMD_BEGIN_DOWNLOAD, payload, timeout=BEGIN_TIMEOUT)
        if not ok:
            print(f"BEGIN_DOWNLOAD failed: {proto.error_name(err)}")
            return False
        print("BEGIN_DOWNLOAD: OK (slot erased)")

        offset = 0
        total_chunks = (size + DATA_CHUNK - 1) // DATA_CHUNK
        chunk_idx = 0
        t0 = time.time()

        while offset < size:
            chunk = image[offset:offset + DATA_CHUNK]
            dpayload = proto.pack_data(offset, chunk)
            ok, _, err = self._send_and_wait(proto.CMD_DATA, dpayload)
            if not ok:
                print(f"\nDATA failed at offset {offset}: {proto.error_name(err)}")
                self._send_and_wait(proto.CMD_ABORT, b"")
                return False

            offset += len(chunk)
            chunk_idx += 1
            if chunk_idx % 16 == 0 or offset >= size:
                pct = (offset * 100) // size
                elapsed = time.time() - t0
                rate = offset / elapsed if elapsed > 0 else 0
                sys.stdout.write(f"\r  [{chunk_idx}/{total_chunks}] {pct:3d}% "
                                 f"({offset}/{size} bytes, {rate/1024:.1f} KB/s)")
                sys.stdout.flush()

        sys.stdout.write("\n")

        ok, _, err = self._send_and_wait(proto.CMD_END_DOWNLOAD, b"", timeout=1.0)
        if not ok:
            print(f"END_DOWNLOAD failed: {proto.error_name(err)}")
            return False
        print("END_DOWNLOAD: OK (image verified)")

        if not verify_only:
            if self.jump(slot):
                print("Application started.")
        return True

    def listen(self):
        print(f"Listening on {self.ser.portstr} at {self.ser.baudrate} baud. Ctrl+C to exit.")
        try:
            while True:
                time.sleep(0.1)
        except KeyboardInterrupt:
            pass


SLOT_MAP = {"a": proto.SLOT_A, "b": proto.SLOT_B, "active": proto.SLOT_ACTIVE}


def main():
    ap = argparse.ArgumentParser(description="Minimal Secure Bootloader programmer")
    ap.add_argument("--port", default=DEFAULT_PORT)
    ap.add_argument("--baud", type=int, default=DEFAULT_BAUD)
    ap.add_argument("-v", "--verbose", action="store_true")

    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("ping")
    sub.add_parser("info")

    p_flash = sub.add_parser("flash")
    p_flash.add_argument("file")
    p_flash.add_argument("--slot", choices=["a", "b"], default="a")
    p_flash.add_argument("--no-jump", action="store_true")

    p_erase = sub.add_parser("erase")
    p_erase.add_argument("--slot", choices=["a", "b"], required=True)

    p_jump = sub.add_parser("jump")
    p_jump.add_argument("--slot", choices=["a", "b", "active"], default="active")

    sub.add_parser("reboot")
    sub.add_parser("listen")

    args = ap.parse_args()
    client = BootloaderClient(args.port, args.baud, verbose=args.verbose)
    try:
        if args.cmd == "ping":
            sys.exit(0 if client.ping() else 1)
        elif args.cmd == "info":
            sys.exit(0 if client.info() else 1)
        elif args.cmd == "erase":
            sys.exit(0 if client.erase(SLOT_MAP[args.slot]) else 1)
        elif args.cmd == "flash":
            sys.exit(0 if client.flash(args.file, SLOT_MAP[args.slot], verify_only=args.no_jump) else 1)
        elif args.cmd == "jump":
            sys.exit(0 if client.jump(SLOT_MAP[args.slot]) else 1)
        elif args.cmd == "reboot":
            sys.exit(0 if client.reboot() else 1)
        elif args.cmd == "listen":
            client.listen()
            sys.exit(0)
    except KeyboardInterrupt:
        print("\nAborted.")
        sys.exit(130)
    finally:
        client.close()


if __name__ == "__main__":
    main()
