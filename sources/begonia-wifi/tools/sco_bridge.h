/* SPDX-License-Identifier: GPL-2.0 */
#ifndef SCO_BRIDGE_H
#define SCO_BRIDGE_H
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

void sco_init(int vhci_fd, pthread_mutex_t *vhci_lock);
/* an HCI event from the controller (H4 frame) */
void sco_event(const uint8_t *f, size_t n);
/* an H4 frame from the host: 1 if it was SCO data (taken, not forwarded) */
int sco_host_packet(const uint8_t *f, size_t n);
#endif
