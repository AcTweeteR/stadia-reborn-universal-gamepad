# ARM Linkage & Reachability Audit

- Check status: **PASS**

| ELF | text | data | bss | bin bytes | delta vs v0.2.0 | reachable/total fn |
|---|---:|---:|---:|---:|---:|---:|
| `suf-ram` | 55164 | 76 | 13616 | 55600 | +32372 | 422/423 |
| `suf-xip` | 55248 | 76 | 13616 | 57084 | +32200 | 421/422 |
| `suf-ram-integ` | 66588 | 76 | 16388 | 67024 | +43796 | 525/533 |
| `suf-xip-integ` | 66672 | 76 | 14340 | 68508 | +43624 | 524/532 |
| `suf-ram-minimal` | 29308 | 76 | 5236 | 29744 | +6516 | 241/242 |
| `suf-xip-minimal` | 29392 | 76 | 5236 | 31228 | +6344 | 240/241 |

## `suf-xip` Module Reachability

| Module | Status | Linked | Reachable |
|---|---|---:|---:|
| `settings` | reachable | 9 | 9 |
| `journal` | reachable | 5 | 5 |
| `nor_store` | reachable | 5 | 5 |
| `input_pipeline` | reachable | 6 | 6 |
| `haptics` | reachable | 7 | 7 |
| `profiles/profile_xinput` | reachable | 2 | 2 |
| `profiles/profile_universal_hid` | reachable | 2 | 2 |
| `profiles/profile_stadia` | reachable | 3 | 3 |
| `profiles/profile_switch_pro` | reachable | 5 | 5 |
| `profiles/profile_ds4` | reachable | 3 | 3 |
| `profiles/profile_manager` | reachable | 3 | 3 |
| `profiles/profile_suf_vendor` | reachable | 2 | 2 |
| `wm8904` | reachable | 9 | 9 |
| `ts3a227e` | reachable | 3 | 3 |
| `audio_manager` | reachable | 6 | 6 |
| `uac_bridge` | reachable | 6 | 6 |
| `pcm_stream` | reachable | 3 | 3 |
| `audio_runtime` | reachable | 10 | 10 |
| `sai_edma` | reachable | 5 | 5 |
| `rt_audio_dma` | not_linked | 0 | 0 |
| `rt_clock` | reachable | 2 | 2 |
| `rt_pwm` | not_linked | 0 | 0 |
| `rt_sai_clock` | not_linked | 0 | 0 |
| `bt_protocol` | reachable | 12 | 12 |
| `hci_h4` | reachable | 2 | 2 |
| `hci_boot` | reachable | 7 | 7 |
| `hci_dispatch` | reachable | 19 | 19 |
| `hci_acl` | reachable | 2 | 2 |
| `hci_acl_tx` | reachable | 5 | 5 |
| `l2cap_classic` | reachable | 8 | 8 |
| `sdp_classic` | reachable | 16 | 16 |
| `hid_classic` | reachable | 10 | 10 |
| `ble_crypto` | reachable | 9 | 9 |
| `ble_hogp` | reachable | 24 | 24 |
| `bt_runtime` | reachable | 28 | 28 |
| `power` | reachable | 9 | 9 |
| `recovery` | reachable | 1 | 1 |
| `wifi_manager` | reachable | 1 | 1 |
| `usb_descriptors` | reachable | 10 | 10 |
| `usb_device` | reachable | 12 | 12 |
| `usb_audio` | reachable | 1 | 1 |
| `tud_xinput` | reachable | 9 | 9 |
| `audio_device` | not_linked | 0 | 0 |
| `runtime` | reachable | 6 | 6 |
| `hal_rt1061` | reachable | 48 | 48 |

## `suf-xip-integ` Module Reachability

| Module | Status | Linked | Reachable |
|---|---|---:|---:|
| `settings` | reachable | 9 | 9 |
| `journal` | reachable | 5 | 5 |
| `nor_store` | reachable | 5 | 5 |
| `input_pipeline` | reachable | 6 | 6 |
| `haptics` | reachable | 7 | 7 |
| `profiles/profile_xinput` | reachable | 2 | 2 |
| `profiles/profile_universal_hid` | reachable | 2 | 2 |
| `profiles/profile_stadia` | reachable | 3 | 3 |
| `profiles/profile_switch_pro` | reachable | 5 | 5 |
| `profiles/profile_ds4` | reachable | 3 | 3 |
| `profiles/profile_manager` | reachable | 3 | 3 |
| `profiles/profile_suf_vendor` | reachable | 2 | 2 |
| `wm8904` | reachable | 9 | 9 |
| `ts3a227e` | reachable | 3 | 3 |
| `audio_manager` | reachable | 6 | 6 |
| `uac_bridge` | reachable | 13 | 13 |
| `pcm_stream` | reachable | 8 | 8 |
| `audio_runtime` | reachable | 19 | 19 |
| `sai_edma` | reachable | 8 | 8 |
| `rt_audio_dma` | reachable | 5 | 5 |
| `rt_clock` | reachable | 2 | 2 |
| `rt_pwm` | reachable | 5 | 5 |
| `rt_sai_clock` | reachable | 4 | 4 |
| `bt_protocol` | reachable | 12 | 12 |
| `hci_h4` | reachable | 2 | 2 |
| `hci_boot` | reachable | 7 | 7 |
| `hci_dispatch` | reachable | 19 | 19 |
| `hci_acl` | reachable | 2 | 2 |
| `hci_acl_tx` | reachable | 5 | 5 |
| `l2cap_classic` | reachable | 8 | 8 |
| `sdp_classic` | reachable | 16 | 16 |
| `hid_classic` | reachable | 10 | 10 |
| `ble_crypto` | reachable | 9 | 9 |
| `ble_hogp` | reachable | 24 | 24 |
| `bt_runtime` | reachable | 28 | 28 |
| `power` | reachable | 9 | 9 |
| `recovery` | reachable | 1 | 1 |
| `wifi_manager` | reachable | 1 | 1 |
| `usb_descriptors` | reachable | 10 | 10 |
| `usb_device` | reachable | 12 | 12 |
| `usb_audio` | reachable | 14 | 14 |
| `tud_xinput` | reachable | 9 | 9 |
| `audio_device` | reachable | 27 | 27 |
| `runtime` | reachable | 6 | 6 |
| `hal_rt1061` | reachable | 60 | 60 |
