# SPDX-License-Identifier: MIT
import pytest

from tools.configurator.protocol import (
    MockConfigDevice,
    ProtocolError,
    SufConfig,
    decode_stick_config_response,
    encode_stick_config_get,
    encode_stick_config_set,
)


def test_axis_mask_protocol_roundtrip_and_legacy_import():
    cfg = SufConfig.from_dict({"axis_invert_mask": 6})
    assert SufConfig.from_dict({}).axis_invert_mask == 0
    packet = encode_stick_config_set(cfg)
    assert packet[39] == 0x86
    transport = MockConfigDevice()
    response = transport.handle_packet(packet)
    assert decode_stick_config_response(response)["axis_invert_mask"] == 6
    legacy = bytearray(packet)
    legacy[39] = 0
    assert decode_stick_config_response(transport.handle_packet(bytes(legacy)))["axis_invert_mask"] == 6
    malformed = bytearray(packet)
    malformed[39] = 16
    assert transport.handle_packet(bytes(malformed))[1] != 0
    response = transport.handle_packet(encode_stick_config_get())
    assert decode_stick_config_response(response)["axis_invert_mask"] == 6
    with pytest.raises(ProtocolError):
        SufConfig.from_dict({"axis_invert_mask": 16})
