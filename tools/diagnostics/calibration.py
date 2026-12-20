# SPDX-License-Identifier: MIT
'''Read-only SUF calibration captures. Outputs an adjustment for review.'''
from __future__ import annotations

import argparse
import json
import statistics
import struct
import sys
import time

from ..configurator.protocol import ProtocolError, decode_info_response
from ..flasher.transport import HidTransport, TransportError, _import_hid

USAGE_PAGE = 0xff53
INPUT_REPORT = 0xf0
CHANNEL_COUNT = 6
MIN_SAMPLES = 20


def parse_sample(packet: bytes) -> tuple[int, tuple[int, ...]] | None:
    decode_info_response(packet)
    if packet[21] == 0:
        return None
    sequence, *channels = struct.unpack_from("<I6H", packet, 22)
    if packet[21] != 1 or any(value > 4095 for value in channels):
        raise ProtocolError("Invalid ADC sample.")
    return sequence, tuple(channels)


def calculate(neutral, travel, pressed):
    for phase in (neutral, travel, pressed):
        if len(phase) < MIN_SAMPLES:
            raise ValueError(f"Se requieren {MIN_SAMPLES} muestras distintas en cada fase.")
        if any(len(row) != CHANNEL_COUNT or any(type(v) is not int or not 0 <= v <= 4095 for v in row)
               for row in phase):
            raise ValueError("Muestras ADC inválidas.")
    neutral_columns = list(zip(*neutral))
    travel_columns = list(zip(*travel))
    pressed_columns = list(zip(*pressed))
    if any(max(axis) - min(axis) > 80 for axis in neutral_columns):
        raise ValueError("El mando se movió durante la fase de reposo.")
    center = [int(statistics.median(axis)) for axis in neutral_columns]
    spans = []
    for zero, axis in zip(center[:4], travel_columns[:4]):
        ranked = sorted(axis)
        edge = max(1, len(ranked) // 20)
        spans.append(min(zero - ranked[edge], ranked[-edge-1] - zero))
    if any(span < 100 for span in spans):
        raise ValueError("Falta movimiento a ambos lados de algún eje.")
    active = [int(statistics.median(ch)) for ch in pressed_columns[4:]]
    if any(abs(a - b) < 100 for a, b in zip(center[4:], active)):
        raise ValueError("Falta recorrido de uno o ambos gatillos.")
    return {"stick_center": center[:4], "stick_halfspan": spans,
            "trig_idle_adc": center[4:], "trig_full_adc": active}


def capture(transport, seconds, *, seen=None):
    if seen is None:
        seen = set()
    deadline = time.monotonic() + seconds
    samples = []
    while time.monotonic() < deadline:
        entry = parse_sample(transport.get_feature_report(INPUT_REPORT, 64))
        if entry is not None and entry[0] not in seen:
            seen.add(entry[0])
            samples.append(entry[1])
        time.sleep(0.02)
    return samples


def main():
    parser = argparse.ArgumentParser(description="Mide ADC SUF y genera una propuesta JSON sin escribir en el mando.")
    parser.parse_args()
    try:
        interfaces = _import_hid().enumerate()
    except (OSError, TransportError) as exc:
        parser.exit(2, f"No se pudo enumerar HID. {exc}\n")
    candidates = [entry for entry in interfaces
                  if entry.get("usage_page") == USAGE_PAGE and entry.get("usage") == 1]
    if len(candidates) != 1:
        parser.exit(2, "Se necesita una única interfaz de configuración SUF.\n")
    entry = candidates[0]
    try:
        with HidTransport(entry["vendor_id"], entry["product_id"], entry["path"]) as transport:
            if parse_sample(transport.get_feature_report(INPUT_REPORT, 64)) is None:
                raise ValueError("La interfaz no ofrece una muestra ADC válida.")
            seen = set()
            print("Deja todos los mandos en reposo y pulsa Intro.", file=sys.stderr)
            input()
            neutral = capture(transport, 2, seen=seen)
            print("Pulsa Intro y recorre ambos sticks en círculos durante 5 segundos.", file=sys.stderr)
            input()
            travel = capture(transport, 5, seen=seen)
            print("Mantén ambos gatillos a fondo y pulsa Intro.", file=sys.stderr)
            input()
            pressed = capture(transport, 2, seen=seen)
        print(json.dumps(calculate(neutral, travel, pressed), indent=2))
    except (ValueError, ProtocolError, TransportError, OSError, EOFError) as exc:
        parser.exit(2, f"Calibración incompleta. {exc}\n")


if __name__ == "__main__":
    main()
