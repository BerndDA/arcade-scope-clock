/*
 * Gamepad over BLE, see pad.h. After BTstack's hog_host_demo.
 *
 * Search: an active scan for the name "Scope Clock Pad" (it may only be in
 * the scan response), so no other HID device nearby gets picked. Then
 * connect, pair ("Just Works", bonding: the pad has no display), find the
 * HID service and take its input reports. The pad's address goes into
 * BTstack's flash storage (TLV), so the next start connects to it directly;
 * a lost connection is retried, after 10 s without luck it searches again.
 * Connection timing: 7.5 to 15 ms, latency 0, 4 s timeout (BTstack's own
 * 10-30 ms with latency 4 made the pad ask for 30-45 ms, meant for macOS).
 *
 * Everything here runs in the CYW43 driver's background interrupt on core 0
 * (BTstack's run loop). It only sets the state and queues log lines; the
 * main loop prints them (pad_poll), so a printf can't block the radio.
 */
#include "pad.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "btstack.h"
#include "btstack_tlv.h"
#include "ble/gatt-service/hids_host.h"
#include "clock_gatt.h"
#include "pico/cyw43_arch.h"

static const char PAD_NAME[] = "Scope Clock Pad";
#define TLV_TAG_PAD (((uint32_t)'P' << 24) | ((uint32_t)'A' << 16) | ((uint32_t)'D' << 8) | 'S')

static enum { W4_WORKING, SCANNING, W4_CONNECTED, W4_ENCRYPTED, W4_HID, READY, W4_RETRY } state = W4_WORKING;

typedef struct {
	bd_addr_t addr;
	bd_addr_type_t addr_type;
} pad_addr_t;

static pad_addr_t pad_addr, stored;
static bool have_addr, stored_ok;
static hci_con_handle_t con = HCI_CON_HANDLE_INVALID;
static uint16_t hids_cid;
static uint8_t descriptor_storage[300];
static btstack_timer_source_t timer;
static btstack_packet_callback_registration_t hci_cb, sm_cb;
static const btstack_tlv_t *tlv;
static void *tlv_ctx;
static int connect_tries;

static volatile struct pad_state cur;
static volatile bool log_reports;

/* ---- Log lines for the main loop */
#define LOGN 8
static char logq[LOGN][80];
static volatile uint32_t log_head, log_tail;

static void note(const char *fmt, ...)
{
	if (log_head - log_tail >= LOGN) return;   /* full: dropped */
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(logq[log_head % LOGN], sizeof logq[0], fmt, ap);
	va_end(ap);
	log_head++;
}

void pad_poll(void)
{
	while (log_tail != log_head) {
		printf("pad: %s\n", logq[log_tail % LOGN]);
		log_tail++;
	}
}

/* ---- The report: buttons, X, Y (16-bit little endian: 0, 16384 or 32767), hat */
static void on_report(const uint8_t *r, uint16_t len)
{
	if (log_reports) {
		char hex[3 * 12 + 1] = "";
		for (int i = 0; i < len && i < 12; i++) snprintf(hex + 3 * i, 4, " %02x", r[i]);
		note("report%s", hex);
	}
	if (len == 7) { r++; len--; }   /* BTstack puts the report ID first */
	if (len != 6) return;
	uint16_t x = (uint16_t)(r[1] | r[2] << 8), y = (uint16_t)(r[3] | r[4] << 8);
	struct pad_state s = {true, x < 8192, x > 24576, y < 8192, y > 24576, r[0]};
	cur = s;
}

/* ---- Connection steps */
static void start_scan(void)
{
	note("searching for \"%s\"", PAD_NAME);
	state = SCANNING;
	gap_set_scan_parameters(1, 48, 48);   /* active: the name may be in the scan response */
	gap_start_scan();
}

static void retry_timeout(btstack_timer_source_t *ts);

static void set_timer(uint32_t ms)
{
	btstack_run_loop_remove_timer(&timer);
	btstack_run_loop_set_timer(&timer, ms);
	btstack_run_loop_set_timer_handler(&timer, retry_timeout);
	btstack_run_loop_add_timer(&timer);
}

static void connect_stored(void)
{
	state = W4_CONNECTED;
	connect_tries++;
	set_timer(10000);
	gap_connect(pad_addr.addr, pad_addr.addr_type);
}

/* No connection within 10 s, or the pause after a disconnect */
static void retry_timeout(btstack_timer_source_t *ts)
{
	(void)ts;
	if (state == W4_CONNECTED) {
		gap_connect_cancel();
		note("not found at %s", bd_addr_to_str(pad_addr.addr));
		start_scan();
	} else if (state == W4_RETRY) {
		if (have_addr && connect_tries < 2) connect_stored();
		else start_scan();
	}
}

static void start(void)
{
	connect_tries = 0;
	if (have_addr) {
		note("connecting to %s", bd_addr_to_str(pad_addr.addr));
		connect_stored();
	} else {
		start_scan();
	}
}

static bool adv_has_name(const uint8_t *packet)
{
	const uint8_t *data = gap_event_advertising_report_get_data(packet);
	uint8_t len = gap_event_advertising_report_get_data_length(packet);
	ad_context_t ctx;

	for (ad_iterator_init(&ctx, len, data); ad_iterator_has_more(&ctx); ad_iterator_next(&ctx)) {
		uint8_t type = ad_iterator_get_data_type(&ctx);
		if (type != BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME && type != BLUETOOTH_DATA_TYPE_SHORTENED_LOCAL_NAME) continue;
		if (ad_iterator_get_data_len(&ctx) == strlen(PAD_NAME) &&
		    !memcmp(ad_iterator_get_data(&ctx), PAD_NAME, strlen(PAD_NAME)))
			return true;
	}
	return false;
}

static void hid_event(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size)
{
	(void)packet_type;
	(void)channel;
	(void)size;
	if (hci_event_packet_get_type(packet) != HCI_EVENT_GATTSERVICE_META) return;

	switch (hci_event_gattservice_meta_get_subevent_code(packet)) {
	case GATTSERVICE_SUBEVENT_HID_SERVICE_CONNECTED: {
		uint8_t status = gattservice_subevent_hid_service_connected_get_status(packet);
		if (status != ERROR_CODE_SUCCESS) {
			note("no HID service (status 0x%02x)", status);
			gap_disconnect(con);
			break;
		}
		/* Stored only when new: every flash write pauses the beam */
		if (tlv && (!stored_ok || memcmp(&stored, &pad_addr, sizeof pad_addr))) {
			tlv->store_tag(tlv_ctx, TLV_TAG_PAD, (const uint8_t *)&pad_addr, sizeof pad_addr);
			stored = pad_addr;
			stored_ok = true;
		}
		have_addr = true;
		connect_tries = 0;
		state = READY;
		struct pad_state s = {true, false, false, false, false, 0};
		cur = s;
		note("connected");
		break;
	}
	case GATTSERVICE_SUBEVENT_HID_REPORT:
		on_report(gattservice_subevent_hid_report_get_report(packet), gattservice_subevent_hid_report_get_report_len(packet));
		break;
	case GATTSERVICE_SUBEVENT_HID_SERVICE_DISCONNECTED:
		break;   /* the HCI disconnect handles it */
	default:
		break;
	}
}

static void hci_event(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size)
{
	(void)channel;
	(void)size;
	if (packet_type != HCI_EVENT_PACKET) return;

	switch (hci_event_packet_get_type(packet)) {
	case BTSTACK_EVENT_STATE:
		if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING && state == W4_WORKING) start();
		break;
	case GAP_EVENT_ADVERTISING_REPORT:
		if (state != SCANNING || !adv_has_name(packet)) break;
		gap_stop_scan();
		gap_event_advertising_report_get_address(packet, pad_addr.addr);
		pad_addr.addr_type = (bd_addr_type_t)gap_event_advertising_report_get_address_type(packet);
		note("found %s", bd_addr_to_str(pad_addr.addr));
		connect_tries = 0;
		connect_stored();
		break;
	case HCI_EVENT_LE_META:
		if (hci_event_le_meta_get_subevent_code(packet) != HCI_SUBEVENT_LE_CONNECTION_UPDATE_COMPLETE) break;
		note("link %u.%02u ms, latency %u",
		     hci_subevent_le_connection_update_complete_get_conn_interval(packet) * 125 / 100,
		     hci_subevent_le_connection_update_complete_get_conn_interval(packet) * 125 % 100,
		     hci_subevent_le_connection_update_complete_get_conn_latency(packet));
		break;
	case HCI_EVENT_META_GAP:
		if (hci_event_gap_meta_get_subevent_code(packet) != GAP_SUBEVENT_LE_CONNECTION_COMPLETE) break;
		if (state != W4_CONNECTED) break;
		btstack_run_loop_remove_timer(&timer);
		if (gap_subevent_le_connection_complete_get_status(packet) != ERROR_CODE_SUCCESS) {
			note("connect failed (0x%02x)", gap_subevent_le_connection_complete_get_status(packet));
			state = W4_RETRY;
			set_timer(1000);
			break;
		}
		con = gap_subevent_le_connection_complete_get_connection_handle(packet);
		note("link %u.%02u ms, latency %u",
		     gap_subevent_le_connection_complete_get_conn_interval(packet) * 125 / 100,
		     gap_subevent_le_connection_complete_get_conn_interval(packet) * 125 % 100,
		     gap_subevent_le_connection_complete_get_conn_latency(packet));
		state = W4_ENCRYPTED;
		sm_request_pairing(con);   /* the bond's keys if it has one, else pairing */
		break;
	case HCI_EVENT_DISCONNECTION_COMPLETE: {
		uint8_t reason = hci_event_disconnection_complete_get_reason(packet);
		con = HCI_CON_HANDLE_INVALID;
		struct pad_state s = {0};
		cur = s;
		if (state == SCANNING || state == W4_WORKING) break;
		note("disconnected (reason 0x%02x)", reason);
		state = W4_RETRY;
		set_timer(500);
		break;
	}
	default:
		break;
	}
}

static void sm_event(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size)
{
	(void)channel;
	(void)size;
	if (packet_type != HCI_EVENT_PACKET) return;
	bool go = false;

	switch (hci_event_packet_get_type(packet)) {
	case SM_EVENT_JUST_WORKS_REQUEST:
		sm_just_works_confirm(sm_event_just_works_request_get_handle(packet));
		break;
	case SM_EVENT_NUMERIC_COMPARISON_REQUEST:
		sm_numeric_comparison_confirm(sm_event_numeric_comparison_request_get_handle(packet));
		break;
	case SM_EVENT_PAIRING_COMPLETE:
		if (sm_event_pairing_complete_get_status(packet) == ERROR_CODE_SUCCESS) {
			note("paired");
			go = true;
		} else {
			note("pairing failed (0x%02x, reason %u)", sm_event_pairing_complete_get_status(packet),
			     sm_event_pairing_complete_get_reason(packet));
			gap_disconnect(con);
		}
		break;
	case SM_EVENT_REENCRYPTION_COMPLETE:
		if (sm_event_reencryption_complete_get_status(packet) == ERROR_CODE_SUCCESS) go = true;
		else {
			/* The pad lost its bond (reflashed?): forget ours and pair anew */
			note("old pairing refused, pairing anew");
			gap_delete_bonding(pad_addr.addr_type, pad_addr.addr);
			sm_request_pairing(con);
		}
		break;
	default:
		break;
	}
	if (go && state == W4_ENCRYPTED) {
		state = W4_HID;
		hids_host_connect(con, hid_event, HID_PROTOCOL_MODE_REPORT, &hids_cid);
	}
}

void pad_init(void)
{
	cyw43_thread_enter();
	l2cap_init();
	sm_init();
	sm_set_io_capabilities(IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
	sm_set_authentication_requirements(SM_AUTHREQ_SECURE_CONNECTION | SM_AUTHREQ_BONDING);
	sm_set_secure_connections_only_mode(false);   /* BTstack's default; the pad pairs legacy */
	/* 7.5-15 ms, latency 0, 4 s supervision timeout; scan values as BTstack's */
	gap_set_connection_parameters(0x0060, 0x0030, 6, 12, 0, 400, 0, 0);
	gatt_client_init();
	att_server_init(profile_data, NULL, NULL);
	hids_host_init(descriptor_storage, sizeof descriptor_storage);
	hci_cb.callback = hci_event;
	hci_add_event_handler(&hci_cb);
	sm_cb.callback = sm_event;
	sm_add_event_handler(&sm_cb);

	btstack_tlv_get_instance(&tlv, &tlv_ctx);
	memset(&pad_addr, 0, sizeof pad_addr);   /* padding too: it is compared and stored */
	if (tlv && tlv->get_tag(tlv_ctx, TLV_TAG_PAD, (uint8_t *)&pad_addr, sizeof pad_addr) == (int)sizeof pad_addr) {
		have_addr = stored_ok = true;
		stored = pad_addr;
	}
	hci_power_control(HCI_POWER_ON);
	cyw43_thread_exit();
}

struct pad_state pad_get(void)
{
	struct pad_state s = cur;

	return s;
}

void pad_set_log(bool on)
{
	log_reports = on;
}

void pad_forget(void)
{
	cyw43_thread_enter();
	if (con != HCI_CON_HANDLE_INVALID) gap_disconnect(con);
	if (have_addr) gap_delete_bonding(pad_addr.addr_type, pad_addr.addr);
	if (tlv) tlv->delete_tag(tlv_ctx, TLV_TAG_PAD);
	have_addr = stored_ok = false;
	state = SCANNING;   /* the disconnect event then leaves it alone */
	btstack_run_loop_remove_timer(&timer);
	start_scan();
	cyw43_thread_exit();
}
