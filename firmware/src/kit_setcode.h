/* SPDX-License-Identifier: GPL-3.0-only */
/* Set codes over USB-MIDI SysEx: the site (or any page) asks for the working way's code, or sends one (setcode.h has the
 * bytes and the protocol: F0 7D 'S' 'M' cmd ... F7, cmd 0 HELLO, 1 GET, 2 PUT). Every request gets one reply with the same cmd.
 *
 * Use: include it after setapp.h, setcode.h and kit_mirror.h, and call setcode_poll() each main-loop pass, after backup_poll and
 * before platform_poll. It claims only frames with its own header, so mirror_poll, backup_poll and the OTA keep theirs.
 * Returns SC_TOOK when a code changed the workshop (the caller draws again and saves), SC_GAVE when it sent one, else 0. */
#ifndef KIT_SETCODE_H
#define KIT_SETCODE_H
#include "setcode.h"

static uint8_t sc_reply[SC_REPLY];

static uint32_t setcode_poll(void)
{
    const uint8_t *p;
    uint32_t n, w, event = 0;
    if (ota_frame_get(&p, &n) && (w = sc_handle(p, n, sc_reply, &event)) != 0) {
        ota_frame_done();
#ifndef DINGHY_HOST
        if (usb.config) ota_wire_send(sc_reply, w);
#endif
    }
    return event;
}

#endif
