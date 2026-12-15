/* The Bluetooth LE MIDI instrument, see midi_bt.h. BTstack runs in the background, in interrupts on core 0. */
#include "midi_bt.h"

#include <stdio.h>

#include "btstack.h"
#include "hardware/sync.h"
#include "midi_ble.h"
#include "midi_gatt.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

#define MIDI_VALUE ATT_CHARACTERISTIC_7772E5DB_3868_4112_A1A9_F2669D106BF3_01_VALUE_HANDLE

static const uint8_t adv[] = {
	2, BLUETOOTH_DATA_TYPE_FLAGS, 0x06,
	17, BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_128_BIT_SERVICE_CLASS_UUIDS,
	0x00, 0xC7, 0xC4, 0x4E, 0xE3, 0x6C, 0x51, 0xA7, 0x33, 0x4B, 0xE8, 0xED, 0x5A, 0x0E, 0xB8, 0x03,
};
static const uint8_t scan[] = {
	11, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME, 'S', 'I', 'D', ' ', 'b', 'r', 'i', 'd', 'g', 'e',
};

static btstack_packet_callback_registration_t hci_cb;
static volatile hci_con_handle_t con = HCI_CON_HANDLE_INVALID;

/* From BTstack's interrupt to the main loop */
#define QSIZE 1024
static struct { uint32_t due; uint8_t st, d1, d2; } q[QSIZE];
static volatile uint32_t q_head, q_tail, lost;

static void put(uint32_t due, uint8_t st, uint8_t d1, uint8_t d2)
{
	uint32_t t = q_tail;
	if (t - q_head >= QSIZE) {
		lost++;
		return;
	}
	q[t % QSIZE].due = due;
	q[t % QSIZE].st = st;
	q[t % QSIZE].d1 = d1;
	q[t % QSIZE].d2 = d2;
	__dmb();
	q_tail = t + 1;
}

static int on_write(hci_con_handle_t c, uint16_t handle, uint16_t mode, uint16_t offset, uint8_t *data, uint16_t size)
{
	(void)c;
	if (handle == MIDI_VALUE && mode == ATT_TRANSACTION_MODE_NONE && offset == 0)
		mb_packet(data, size, time_us_32(), put);
	return 0;   /* also for the notification switch: the bridge has nothing to say */
}

static uint16_t on_read(hci_con_handle_t c, uint16_t handle, uint16_t offset, uint8_t *buf, uint16_t size)
{
	(void)c; (void)handle; (void)offset; (void)buf; (void)size;
	return 0;   /* empty, as the specification wants it */
}

static void on_hci(uint8_t type, uint16_t channel, uint8_t *packet, uint16_t size)
{
	(void)channel;
	(void)size;
	if (type != HCI_EVENT_PACKET) return;
	switch (hci_event_packet_get_type(packet)) {
	case HCI_EVENT_LE_META:
		if (hci_event_le_meta_get_subevent_code(packet) != HCI_SUBEVENT_LE_CONNECTION_COMPLETE) break;
		if (hci_subevent_le_connection_complete_get_status(packet)) break;
		mb_reset();
		con = hci_subevent_le_connection_complete_get_connection_handle(packet);
		gap_request_connection_parameter_update(con, 12, 12, 0, 400);   /* 15 ms, the shortest Apple grants */
		break;
	case HCI_EVENT_DISCONNECTION_COMPLETE:
		con = HCI_CON_HANDLE_INVALID;   /* BTstack advertises again by itself */
		break;
	default:
		break;
	}
}

bool midi_bt_init(void)
{
	static bd_addr_t none;

	if (cyw43_arch_init()) return false;
	l2cap_init();
	sm_init();
	att_server_init(profile_data, on_read, on_write);
	hci_cb.callback = on_hci;
	hci_add_event_handler(&hci_cb);
	gap_advertisements_set_params(0x30, 0x60, 0, 0, none, 0x07, 0);
	gap_advertisements_set_data(sizeof adv, (uint8_t *)adv);
	gap_scan_response_set_data(sizeof scan, (uint8_t *)scan);
	gap_advertisements_enable(1);
	return hci_power_control(HCI_POWER_ON) == 0;
}

bool midi_bt_next(uint32_t now, uint8_t *status, uint8_t *d1, uint8_t *d2)
{
	uint32_t h = q_head;
	if (h == q_tail) return false;
	__dmb();
	if ((int32_t)(q[h % QSIZE].due - now) > 0) return false;
	*status = q[h % QSIZE].st;
	*d1 = q[h % QSIZE].d1;
	*d2 = q[h % QSIZE].d2;
	__dmb();
	q_head = h + 1;
	return true;
}

bool midi_bt_connected(void)
{
	return con != HCI_CON_HANDLE_INVALID;
}

void midi_bt_stats(uint32_t *messages, uint32_t *l)
{
	*messages = q_tail;
	*l = lost;
}
