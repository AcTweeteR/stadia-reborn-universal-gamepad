# SPDX-License-Identifier: MIT
import struct

import pytest

from tools.configurator.protocol import MockConfigDevice, ProtocolError, encode_info_get
from tools.diagnostics.calibration import calculate, parse_sample


def test_calibration_translates_raw_counts_and_refuses_incomplete_motion():
    neutral = [(2000, 2048, 2010, 2005, 1700, 500)] * 30
    travel = [(500, 548, 510, 505, 1700, 500)] * 12 + [(3500, 3548, 3510, 3505, 1700, 500)] * 12
    pressed = [(2000, 2048, 2010, 2005, 600, 1600)] * 30
    assert calculate(neutral, travel, pressed) == {
        "stick_center": [2000, 2048, 2010, 2005], "stick_halfspan": [1500] * 4,
        "trig_idle_adc": [1700, 500], "trig_full_adc": [600, 1600],
    }
    with pytest.raises(ValueError):
        calculate(neutral, neutral, pressed)
    with pytest.raises(ValueError):
        calculate(neutral, travel, neutral)


def test_adc_report_requires_validity_and_12_bit_data():
    packet = bytearray(MockConfigDevice().handle_packet(encode_info_get()))
    assert parse_sample(bytes(packet)) is None
    packet[21] = 1
    struct.pack_into("<I6H", packet, 22, 42, 4095, 1, 2, 3, 4, 5)
    assert parse_sample(bytes(packet)) == (42, (4095, 1, 2, 3, 4, 5))
    packet[27] = 16
    with pytest.raises(ProtocolError):
        parse_sample(bytes(packet))
