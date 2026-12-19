/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../../firmware/bluetooth/hci_acl_tx.h"
#include "../../firmware/bluetooth/l2cap_classic.h"

static uint8_t frame[32];
static size_t size;
static int write_frame(void *context, const uint8_t *data, size_t length) {
    if (context) return -1;
    assert(length <= sizeof(frame));
    memcpy(frame, data, length);
    size = length;
    return 0;
}

int main(void) {
    suf_acl_tx_t tx;
    const uint8_t payload[] = {7,8,9,10,11};
    const uint8_t first[] = {2,0x42,0x20,6,0,5,0,1,0,7,8};
    const uint8_t continuation[] = {2,0x42,0x10,3,0,9,10,11};
    const uint8_t wrong[] = {0x13,5,1,0x43,0,1,0};
    const uint8_t complete[] = {0x13,5,1,0x42,0,1,0};
    const uint8_t over[] = {0x13,5,1,0x42,0,2,0};
    assert(!suf_acl_tx_init(&tx, 0x42, 3, 1, write_frame, NULL));
    assert(suf_acl_tx_init(&tx, 0x42, 6, 1, write_frame, NULL));
    for (unsigned i=0; i<SUF_ACL_TX_QUEUE_DEPTH; ++i)
        assert(suf_acl_tx_enqueue(&tx, 1, payload, sizeof(payload)));
    assert(!suf_acl_tx_enqueue(&tx,1,payload,sizeof(payload)));
    assert(suf_acl_tx_pump(&tx)==1 && size==sizeof(first) && !memcmp(frame,first,size));
    assert(suf_acl_tx_pump(&tx)==0 && suf_acl_tx_event(&tx,wrong,sizeof(wrong)));
    assert(!suf_acl_tx_event(&tx,over,sizeof(over)) && suf_acl_tx_pump(&tx)==0);
    assert(!suf_acl_tx_event(&tx,complete,sizeof(complete)-1));
    assert(suf_acl_tx_event(&tx,complete,sizeof(complete)));
    assert(suf_acl_tx_pump(&tx)==1 && size==sizeof(continuation) && !memcmp(frame,continuation,size));
    assert(suf_acl_tx_enqueue(&tx,1,payload,sizeof(payload))); /* queue wraps */
    suf_acl_tx_disconnect(&tx);
    assert(suf_acl_tx_pump(&tx)==-1 && !suf_acl_tx_event(&tx,complete,sizeof(complete)));
    assert(suf_acl_tx_init(&tx,0x42,6,1,write_frame,&tx));
    assert(suf_acl_tx_enqueue(&tx,1,payload,sizeof(payload)));
    assert(suf_acl_tx_pump(&tx)==-1 && !suf_acl_tx_enqueue(&tx,1,payload,sizeof(payload)));
    /* L2CAP responder sends two PDUs through the real ACL callback. */
    suf_classic_link_t link;
    const uint8_t open_sdp[] = {2,7,4,0,1,0,0x42,0};
    const uint8_t accept[] = {2,0x42,0x20,16,0,12,0,1,0,3,7,8,0,0x40,0,0x42,0,0,0,0,0};
    assert(suf_acl_tx_init(&tx,0x42,24,1,write_frame,NULL));
    suf_classic_link_init(&link,suf_acl_tx_enqueue,&tx);
    assert(suf_classic_signal(&link,open_sdp,sizeof(open_sdp),0));
    assert(tx.count==2 && suf_acl_tx_pump(&tx)==1);
    /* Response has 8-byte parameters in addition to the 4-byte command. */
    assert(size==sizeof(accept) && !memcmp(frame,accept,size));
    assert(suf_acl_tx_pump(&tx)==0);
    assert(suf_acl_tx_event(&tx,complete,sizeof(complete)) && suf_acl_tx_pump(&tx)==1);
    assert(frame[9]==4 && frame[13]==0x42); /* config targets peer CID */
    puts("ACL TX fragmentation, credits and disconnect passed");
}
