# ARM Linkage & Reachability Audit

- Check status: **PASS**

| ELF | text | data | bss | bin bytes | delta vs v0.2.0 | reachable/total fn |
|---|---:|---:|---:|---:|---:|---:|
| `suf-ram` | 53076 | 76 | 13552 | 53512 | +30284 | 414/415 |
| `suf-xip` | 53332 | 76 | 13552 | 55168 | +30284 | 414/415 |
| `suf-ram-integ` | 62972 | 76 | 14244 | 63408 | +40180 | 507/515 |
| `suf-xip-integ` | 63228 | 76 | 14244 | 65064 | +40180 | 507/515 |
| `suf-ram-minimal` | 28260 | 76 | 5212 | 28696 | +5468 | 238/239 |
| `suf-xip-minimal` | 28516 | 76 | 5212 | 30352 | +5468 | 238/239 |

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
| `wm8904` | reachable | 7 | 7 |
| `ts3a227e` | reachable | 3 | 3 |
| `audio_manager` | reachable | 6 | 6 |
| `uac_bridge` | reachable | 5 | 5 |
| `pcm_stream` | reachable | 3 | 3 |
| `audio_runtime` | reachable | 8 | 8 |
| `sai_edma` | reachable | 5 | 5 |
| `rt_audio_dma` | not_linked | 0 | 0 |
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
| `wm8904` | reachable | 7 | 7 |
| `ts3a227e` | reachable | 3 | 3 |
| `audio_manager` | reachable | 6 | 6 |
| `uac_bridge` | reachable | 13 | 13 |
| `pcm_stream` | reachable | 8 | 8 |
| `audio_runtime` | reachable | 19 | 19 |
| `sai_edma` | reachable | 8 | 8 |
| `rt_audio_dma` | reachable | 5 | 5 |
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
| `hal_rt1061` | reachable | 56 | 56 |
