"""Synchronize with an ESP8266 in download mode. Optionally upload an Arduino image."""
import argparse
import os
from pathlib import Path
import struct
import sys
import time

import serial


BAUD = 115200
SYNC = bytes.fromhex("07 07 12 20") + b"\x55" * 32


def slip(data):
    return b"\xc0" + data.replace(b"\xdb", b"\xdb\xdd").replace(b"\xc0", b"\xdb\xdc") + b"\xc0"


class ReplyTimeout(RuntimeError):
    pass


def exchange(port, op, data):
    packet = slip(struct.pack("<BBHI", 0, op, len(data), 0) + data)
    port.write(packet)
    port.flush()
    received = bytearray()
    start = time.monotonic()
    while time.monotonic() - start < 2:
        chunk = port.read(port.in_waiting or 1)
        if not chunk:
            continue
        received.extend(chunk)
        for frame in received.split(b"\xc0")[1:-1]:
            frame = frame.replace(b"\xdb\xdc", b"\xc0").replace(b"\xdb\xdd", b"\xdb")
            if len(frame) < 10 or frame[:2] != bytes([1, op]):
                continue
            size, value = struct.unpack_from("<HI", frame, 2)
            if size != len(frame) - 8:
                continue
            if frame[-2:] != b"\x00\x00":
                raise RuntimeError("ROM returned error " + frame[-2:].hex())
            print("ROM op 0x%02X answered after %.0f ms" % (op, (time.monotonic() - start) * 1000))
            return value
    if packet in received:
        raise RuntimeError("Saw the outgoing packet echoed back, without a ROM response.")
    raise ReplyTimeout("No matching ROM reply to 0x%02X. RX after request (%d bytes): %s" %
                       (op, len(received), received[:128].hex() or "(none)"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="COM8")
    parser.add_argument("--flash", type=Path, metavar="BIN", help="upload this image only after the ROM ID matches")
    args = parser.parse_args()
    if args.flash:
        tool = (Path(os.environ["LOCALAPPDATA"]) / "Arduino15/packages/esp8266/hardware/esp8266"
                / "3.1.2/tools/esptool/esptool.py")
        if not args.flash.is_file() or not tool.is_file():
            parser.error("Cannot find the specified firmware image or Arduino esptool 3.1.2 package.")
        sys.path.insert(0, str(tool.parent))
        import esptool
        image = esptool.LoadFirmwareImage("esp8266", str(args.flash))
        if image.calculate_checksum() != image.checksum or args.flash.stat().st_size > 2 * 1024 * 1024:
            parser.error("Firmware header checksum or image size check failed.")
    with serial.Serial(port=None, baudrate=BAUD, timeout=0.05, write_timeout=2) as port:
        port.port = args.port
        port.dtr = port.rts = False
        port.open()
        port.reset_input_buffer()
        print(f"{args.port} open at {BAUD}. Sending SYNC now.", flush=True)
        for attempt in range(1, 11):
            try:
                exchange(port, 0x08, SYNC)
                break
            except ReplyTimeout as exc:
                print(f"SYNC {attempt}/10: {exc}", flush=True)
                if attempt == 10:
                    raise RuntimeError("Stopped before reading the chip ID or writing flash.") from exc
        magic = exchange(port, 0x0A, struct.pack("<I", 0x40001000))
        if magic != 0xfff0c101:
            raise RuntimeError("Unexpected ROM ID 0x%08X. Stopping." % magic)
        print("Verified ESP8266 ROM ID 0x%08X." % magic, flush=True)
        if args.flash:
            port.timeout = 3
            port.write_timeout = 10
            stub = esptool.ESP8266ROM(port, BAUD).run_stub()
            stub.flash_set_parameters(2 * 1024 * 1024)
            with args.flash.open("rb") as firmware:
                options = argparse.Namespace(addr_filename=[(0, firmware)], compress=True,
                                             no_stub=False, encrypt=False, erase_all=False,
                                             verify=False, flash_mode="keep", flash_freq="keep",
                                             flash_size="keep")
                esptool.write_flash(stub, options)
            print("Upload complete. Release P0 and pulse RST to start MaglevWeb.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError) as exc:
        sys.exit(str(exc))
