/*
 * Gamepad over BLE, see pad.h. After BTstack's hog_host_demo.
 *
 * Search: an active scan for the name "Scope Clock Pad" (it may only be in
 * the scan response), so no other HID device nearby gets picked. Then
 * connect, pair ("Just Works": the pad has no display), find the HID service
 * and take its input reports. Nothing about the pad is stored: every start
 * searches, every connection pairs anew, without bonding. A flash write would
 * darken the beam, and "Just Works" proves nothing about the pad anyway. Its
 * address stays in RAM: a lost connection is retried, after 10 s without luck
 * it searches again.
 * Connection timing: 7.5 to 15 ms, latency 0, 4 s timeout (BTstack's own
 * 10-30 ms with latency 4 made the pad ask for 30-45 ms, meant for macOS).
 *
 * Everything here runs in the CYW43 driver's background interrupt on core 0
 * (BTstack's run loop). It only sets the state and queues log lines; the
 * main loop prints them (pad_poll), so a printf can't block the radio.
 *
 * The card for the pad's screen (pad_card_*): once the HID service runs,
 * look for the pad's card characteristic (firmware/odroid-go-gamepad, same
 * UUID); a pad without it (an older firmware) just gets no cards. A card
 * goes out in chunks of the ATT MTU less 4 bytes, written without response
 * as fast as BTstack can take them, each with a header byte: 0x80 the first,
 * 0x40 the last. A new card restarts the transfer; after a reconnect the
 * latest card is sent again.
 *
 * A card may carry the scene's picture after its text: a 0 byte, the number
 * of shapes (u16), then each shape as int16 cx, cy, rx, ry (picture units
 * times 8192) and u8 mux, mask (scope_orbit_shape in common/scope; a
 * windowed line, scope_dl_window, goes as the plain line it lights). The
 * picture is a snapshot of one frame's display list; while one is asked for
 * (pad_picture_later), the card waits for it, so text and picture arrive
 * together.
 *
 * The menu's card (pad_overlay_*) goes out over the scene's, without a
 * picture and without waiting for one; the scene's cards meanwhile are kept
 * aside, and the latest goes out again when the menu closes.
 *
 * With PAD_FILES (the clock and Doom, not the SNES games) also the question for the pad's files (pad_files_*,
 * ../../../common/pad/padlink.h): looked for once the card's characteristic is found.
 */
#include "pad.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "btstack.h"
#include "btstack_tlv.h"
#include "ble/le_device_db_tlv.h"
#include "ble/gatt-service/hids_host.h"
#include "clock_gatt.h"
#include "pico/cyw43_arch.h"
#include "scope.h"

#ifdef PAD_FILES
#include "padlink.h"
#include "pico/rand.h"
static void files_connected(void);
static void files_gone(void);
#else
static void files_connected(void) {}
static void files_gone(void) {}
#endif

static const char PAD_NAME[] = "Scope Clock Pad";

static enum { W4_WORKING, SCANNING, W4_CONNECTED, W4_ENCRYPTED, W4_HID, READY, W4_RETRY, ASLEEP } state = W4_WORKING;

static bd_addr_t pad_addr;   /* the pad found last */
static bd_addr_type_t pad_addr_type;
static bool have_addr;
static hci_con_handle_t con = HCI_CON_HANDLE_INVALID;
static uint16_t hids_cid;
static uint8_t descriptor_storage[300];
static btstack_timer_source_t timer;
static btstack_packet_callback_registration_t hci_cb, sm_cb;
static int connect_tries;
static bool ready, asleep;   /* BTstack is up; pad_sleep() */

static volatile struct pad_state cur;

/* The card: 5c0c1a01-7d1e-4b8a-9f3e-0d6a5c0c1a00 */
static const uint8_t CARD_UUID[16] = {0x5c, 0x0c, 0x1a, 0x01, 0x7d, 0x1e, 0x4b, 0x8a,
                                      0x9f, 0x3e, 0x0d, 0x6a, 0x5c, 0x0c, 0x1a, 0x00};
static char card[PAD_CARD_MAX], card_next[PAD_CARD_MAX];   /* card: being sent (BTstack's); card_next: being built (main loop's) */
static uint16_t card_len, card_pos, card_next_len, card_handle;
static bool card_dirty, card_waiting, card_found;
static bool card_held;     /* waiting for its picture */
static bool card_force;    /* the picture changed: send even the same text */
static bool overlay;       /* the menu's card is out: no picture, no waiting for one */
static char scene_card[PAD_CARD_MAX];   /* main loop's: the scene's card while the menu's is out */
static uint16_t scene_len;
#ifndef PIC_SHAPES         /* (firmware/doom sends no picture) */
#define PIC_SHAPES 1024    /* a frame within its 625 orbits has fewer; the rest is left out */
#endif
#define PIC_BYTES (3 + 10 * PIC_SHAPES)
static uint8_t pic[PIC_BYTES];   /* the picture part, sent after the text */
static uint16_t pic_len;
static bool pic_asked;     /* main loop: a picture at pic_at */
static uint32_t pic_at;
static int card_tries;
static btstack_timer_source_t card_timer;
static btstack_context_callback_registration_t card_cb;
static volatile bool log_reports;

/* Against the background; without the radio chip (pad_init never came) there is none */
static bool up;
static void lock(void) { if (up) cyw43_thread_enter(); }
static void unlock(void) { if (up) cyw43_thread_exit(); }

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

static void connect_pad(void)
{
	state = W4_CONNECTED;
	connect_tries++;
	set_timer(10000);
	gap_connect(pad_addr, pad_addr_type);
}

/* No connection within 10 s, or the pause after a disconnect */
static void retry_timeout(btstack_timer_source_t *ts)
{
	(void)ts;
	if (state == W4_CONNECTED) {
		gap_connect_cancel();
		note("not found at %s", bd_addr_to_str(pad_addr));
		start_scan();
	} else if (state == W4_RETRY) {
		if (have_addr && connect_tries < 2) connect_pad();
		else start_scan();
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

/* ---- The card */
static void card_kick(void);

static void card_can_write(void *ctx)
{
	(void)ctx;
	card_waiting = false;
	if (state != READY || !card_handle || !card_dirty || (card_held && !overlay)) return;
	const uint16_t total = (uint16_t)(card_len + (overlay ? 0 : pic_len));
	uint16_t mtu = ATT_DEFAULT_MTU;
	gatt_client_get_mtu(con, &mtu);
	uint8_t chunk[256];
	uint16_t n = (uint16_t)(mtu - 4);   /* the ATT header (3) and ours (1) */
	if (n > sizeof chunk - 1) n = sizeof chunk - 1;
	if (n > total - card_pos) n = (uint16_t)(total - card_pos);
	chunk[0] = (uint8_t)((card_pos == 0 ? 0x80 : 0) | (card_pos + n == total ? 0x40 : 0));
	for (uint16_t i = 0; i < n; i++) {   /* the text, then the picture */
		uint16_t at = (uint16_t)(card_pos + i);
		chunk[1 + i] = at < card_len ? (uint8_t)card[at] : pic[at - card_len];
	}
	if (gatt_client_write_value_of_characteristic_without_response(con, card_handle, (uint16_t)(n + 1), chunk) == ERROR_CODE_SUCCESS) {
		card_pos = (uint16_t)(card_pos + n);
		if (card_pos >= total) {
			card_dirty = false;
			return;
		}
	}
	card_kick();
}

static void card_kick(void)
{
	if (state != READY || !card_handle || !card_dirty || (card_held && !overlay) || card_waiting) return;
	card_waiting = true;   /* first: the callback may come at once */
	card_cb.callback = card_can_write;
	if (gatt_client_request_to_write_without_response(&card_cb, con) != ERROR_CODE_SUCCESS) card_waiting = false;
}

static void card_discover(btstack_timer_source_t *ts);

static void card_gatt_event(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size)
{
	(void)packet_type;
	(void)channel;
	(void)size;
	switch (hci_event_packet_get_type(packet)) {
	case GATT_EVENT_CHARACTERISTIC_QUERY_RESULT: {
		gatt_client_characteristic_t c;
		gatt_event_characteristic_query_result_get_characteristic(packet, &c);
		card_handle = c.value_handle;
		break;
	}
	case GATT_EVENT_QUERY_COMPLETE: {
		uint16_t mtu = ATT_DEFAULT_MTU;
		gatt_client_get_mtu(con, &mtu);
		if (card_handle) note("screen found (MTU %u)", mtu);
		else note("no screen on the pad (no card service)");
		card_found = true;
		card_kick();
		files_connected();
		break;
	}
	default:
		break;
	}
}

/* After the HID service is up: the GATT client may still be busy, so retry */
static void card_discover(btstack_timer_source_t *ts)
{
	(void)ts;
	if (state != READY || card_found) return;
	if (gatt_client_discover_characteristics_for_handle_range_by_uuid128(card_gatt_event, con, 1, 0xffff, CARD_UUID) == ERROR_CODE_SUCCESS)
		return;
	if (++card_tries > 20) return;
	btstack_run_loop_set_timer(&card_timer, 250);
	btstack_run_loop_add_timer(&card_timer);
}

static void card_connected(void)
{
	card_handle = 0;
	card_found = card_waiting = false;
	card_tries = 0;
	card_pos = 0;
	card_dirty = card_len > 0;
	btstack_run_loop_remove_timer(&card_timer);
	btstack_run_loop_set_timer_handler(&card_timer, card_discover);
	btstack_run_loop_set_timer(&card_timer, 100);
	btstack_run_loop_add_timer(&card_timer);
}

#ifdef PAD_FILES
/* ---- The pad's files: 5c0c1a02-7d1e-4b8a-9f3e-0d6a5c0c1a00 */
static const uint8_t FILES_UUID[16] = {0x5c, 0x0c, 0x1a, 0x02, 0x7d, 0x1e, 0x4b, 0x8a,
                                       0x9f, 0x3e, 0x0d, 0x6a, 0x5c, 0x0c, 0x1a, 0x00};
static enum { FILES_OFF, FILES_LOOKS, FILES_FOUND, FILES_LISTENS, FILES_TELLS, FILES_LINKED } files_link;   /* TELLS: subscribing */
static gatt_client_characteristic_t files_chr;
static gatt_client_notification_t files_note;
static btstack_timer_source_t files_timer;
static uint8_t files_msg[PADLINK_ASK], files_nonce[PADLINK_NONCE];   /* BTstack reads the message while it goes out */
static bool files_due;       /* files_msg is to go out */
static int files_tries;
static volatile enum pad_files files_is;
static volatile uint32_t files_ip;

static void files_step(btstack_timer_source_t *ts);
static void files_soon(uint32_t ms)
{
	btstack_run_loop_remove_timer(&files_timer);
	btstack_run_loop_set_timer_handler(&files_timer, files_step);
	btstack_run_loop_set_timer(&files_timer, ms);
	btstack_run_loop_add_timer(&files_timer);
}

static void files_event(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size)
{
	(void)packet_type;
	(void)channel;
	(void)size;
	switch (hci_event_packet_get_type(packet)) {
	case GATT_EVENT_CHARACTERISTIC_QUERY_RESULT:
		gatt_event_characteristic_query_result_get_characteristic(packet, &files_chr);
		files_link = FILES_FOUND;
		break;
	case GATT_EVENT_QUERY_COMPLETE: {
		const uint8_t e = gatt_event_query_complete_get_att_status(packet);
		uint16_t mtu = ATT_DEFAULT_MTU;
		if (files_link == FILES_FOUND) {
			gatt_client_get_mtu(con, &mtu);
			if (mtu < PADLINK_ASK + 3) {
				note("its files can't be asked for (MTU %u)", mtu);
				files_link = FILES_OFF;
				break;
			}
			gatt_client_listen_for_characteristic_value_updates(&files_note, files_event, con, &files_chr);
			files_link = FILES_LISTENS;
			files_soon(1);
		} else if (files_link == FILES_TELLS) {
			files_link = e ? FILES_OFF : FILES_LINKED;
			if (e) note("its files: 0x%02x", e);
			else if (files_is == PAD_FILES_NONE) files_is = PAD_FILES_IDLE;
			if (files_due) files_soon(1);
		} else if (files_link == FILES_LOOKS) {
			files_link = FILES_OFF;   /* an older firmware on the pad */
		} else if (files_link == FILES_LINKED && e) {
			note("its files: asked, 0x%02x", e);
			files_is = PAD_FILES_CANT;
		}
		break;
	}
	case GATT_EVENT_NOTIFICATION: {
		enum padlink_state s;
		uint8_t ip[4];
		uint16_t port;
		if (gatt_event_notification_get_value_handle(packet) != files_chr.value_handle) break;
		if (!padlink_said(gatt_event_notification_get_value(packet), gatt_event_notification_get_value_length(packet), files_nonce, &s, ip, &port)) {
			note("an answer without the key, or to an older question");
			break;
		}
		if (s == PADLINK_JOINS) break;
		files_ip = (uint32_t)ip[0] | (uint32_t)ip[1] << 8 | (uint32_t)ip[2] << 16 | (uint32_t)ip[3] << 24;
		files_is = s == PADLINK_SERVES && port == PADLINK_PORT ? PAD_FILES_SERVES : s == PADLINK_NO_CARD ? PAD_FILES_NO_CARD : PAD_FILES_CANT;
		note("%s", s == PADLINK_SERVES ? "serves its files" : s == PADLINK_NO_CARD ? "no SD card in it" : "it can't join the Wi-Fi");
		break;
	}
	default:
		break;
	}
}

/* The next request; the GATT client does one at a time, so it may have to wait */
static void files_step(btstack_timer_source_t *ts)
{
	uint8_t e = ERROR_CODE_SUCCESS;

	(void)ts;
	if (state != READY) return;
	if (files_link == FILES_LOOKS) e = gatt_client_discover_characteristics_for_handle_range_by_uuid128(files_event, con, 1, 0xffff, FILES_UUID);
	else if (files_link == FILES_LISTENS) {
		files_link = FILES_TELLS;
		e = gatt_client_write_client_characteristic_configuration(files_event, con, &files_chr, GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION);
		if (e) files_link = FILES_LISTENS;
	} else if (files_link == FILES_LINKED && files_due) {
		e = gatt_client_write_value_of_characteristic(files_event, con, files_chr.value_handle, sizeof files_msg, files_msg);
		if (!e) files_due = false;
	}
	if (!e) files_tries = 0;
	else if (++files_tries < 100) files_soon(50);
}

static void files_connected(void)
{
	if (files_link != FILES_OFF) return;
	files_link = FILES_LOOKS;
	files_tries = 0;
	files_soon(20);
}

static void files_gone(void)
{
	btstack_run_loop_remove_timer(&files_timer);
	if (files_link >= FILES_LISTENS) gatt_client_stop_listening_for_characteristic_value_updates(&files_note);
	files_link = FILES_OFF;
	files_due = false;
	files_is = PAD_FILES_NONE;
}

void pad_files_ask(const char *ssid, const char *pass)
{
	uint32_t r[PADLINK_NONCE / 4];

	for (int i = 0; i < PADLINK_NONCE / 4; i++) r[i] = get_rand_32();
	lock();
	if (files_link == FILES_LINKED) {
		memcpy(files_nonce, r, sizeof files_nonce);
		padlink_ask(files_msg, files_nonce, ssid, pass);
		files_is = PAD_FILES_ASKED;
		files_due = true;
		files_tries = 0;
		files_soon(1);
	}
	unlock();
}

enum pad_files pad_files(uint32_t *ip)
{
	if (ip) *ip = files_ip;
	return files_is;
}
#endif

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
		connect_tries = 0;
		state = READY;
		struct pad_state s = {true, false, false, false, false, 0};
		cur = s;
		note("connected");
		card_connected();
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
		if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING && state == W4_WORKING) {
			ready = true;
			if (asleep) state = ASLEEP;
			else start_scan();
		}
		break;
	case GAP_EVENT_ADVERTISING_REPORT:
		if (state != SCANNING || !adv_has_name(packet)) break;
		gap_stop_scan();
		gap_event_advertising_report_get_address(packet, pad_addr);
		pad_addr_type = (bd_addr_type_t)gap_event_advertising_report_get_address_type(packet);
		have_addr = true;
		note("found %s", bd_addr_to_str(pad_addr));
		connect_tries = 0;
		connect_pad();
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
		if (state == ASLEEP && gap_subevent_le_connection_complete_get_status(packet) == ERROR_CODE_SUCCESS) {   /* just before the cancel */
			con = gap_subevent_le_connection_complete_get_connection_handle(packet);
			gap_disconnect(con);
			break;
		}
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
		sm_request_pairing(con);
		break;
	case HCI_EVENT_DISCONNECTION_COMPLETE: {
		uint8_t reason = hci_event_disconnection_complete_get_reason(packet);
		con = HCI_CON_HANDLE_INVALID;
		card_handle = 0;
		card_waiting = false;
		btstack_run_loop_remove_timer(&card_timer);
		files_gone();
		struct pad_state s = {0};
		cur = s;
		if (state == SCANNING || state == W4_WORKING || state == ASLEEP) break;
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
	default:
		break;
	}
	if (go && state == W4_ENCRYPTED) {
		state = W4_HID;
		hids_host_connect(con, hid_event, HID_PROTOCOL_MODE_REPORT, &hids_cid);
	}
}

/* BTstack's storage, instead of the SDK's in the flash: empty, and what
 * BTstack stores (its own keys, made at every start) goes nowhere. */
static int no_tag(void *ctx, uint32_t tag, uint8_t *buffer, uint32_t size)
{
	(void)ctx;
	(void)tag;
	(void)buffer;
	(void)size;
	return 0;
}

static int no_store(void *ctx, uint32_t tag, const uint8_t *data, uint32_t size)
{
	(void)ctx;
	(void)tag;
	(void)data;
	(void)size;
	return 0;
}

static void no_delete(void *ctx, uint32_t tag)
{
	(void)ctx;
	(void)tag;
}

static const btstack_tlv_t no_storage = {no_tag, no_store, no_delete};

void pad_init(void)
{
	up = true;
	lock();
	btstack_tlv_set_instance(&no_storage, NULL);
	le_device_db_tlv_configure(&no_storage, NULL);   /* reads it again: no old pairings */
	l2cap_init();
	sm_init();
	sm_set_io_capabilities(IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
	sm_set_authentication_requirements(SM_AUTHREQ_SECURE_CONNECTION);   /* no bonding */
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

	hci_power_control(HCI_POWER_ON);
	unlock();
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

void pad_sleep(bool on)
{
	lock();
	if (on != asleep) {
		asleep = on;
		if (!ready) {
			/* not up yet: the state event looks at asleep */
		} else if (on) {
			btstack_run_loop_remove_timer(&timer);
			if (state == SCANNING) gap_stop_scan();
			if (state == W4_CONNECTED) gap_connect_cancel();
			state = ASLEEP;
			if (con != HCI_CON_HANDLE_INVALID) gap_disconnect(con);
			struct pad_state s = {0};
			cur = s;
		} else {   /* half a second: an old connection may still be closing */
			connect_tries = 0;
			state = W4_RETRY;
			set_timer(500);
		}
	}
	unlock();
}

/* ---- The card, built by the main loop */
void pad_card_begin(void)
{
	card_next_len = 0;
}

void pad_card_line(char tag, const char *fmt, ...)
{
	if (card_next_len + 3 > PAD_CARD_MAX) return;
	char *p = card_next + card_next_len;
	size_t room = PAD_CARD_MAX - card_next_len;
	*p = tag;
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(p + 1, room - 1, fmt, ap);
	va_end(ap);
	if (n < 0) return;
	if ((size_t)n > room - 3) n = (int)(room - 3);   /* cut: room for the newline */
	for (int i = 1; i <= n; i++)
		if (p[i] == '\n') p[i] = ' ';
	p[n + 1] = '\n';
	card_next_len = (uint16_t)(card_next_len + n + 2);
}

/* card_next goes out (card is written only here, so it can be compared unlocked) */
static void card_out(void)
{
	lock();
	memcpy(card, card_next, card_next_len);
	card_len = card_next_len;
	card_pos = 0;
	card_dirty = card_len > 0;
	card_kick();
	unlock();
}

void pad_card_send(void)
{
	if (overlay) {   /* the menu's card is out: this one waits for the menu to close */
		memcpy(scene_card, card_next, card_next_len);
		scene_len = card_next_len;
		return;
	}
	/* The same again: nothing */
	if (!card_force && card_next_len == card_len && !memcmp(card, card_next, card_len)) return;
	card_force = false;
	card_out();
}

void pad_overlay_send(void)
{
	if (!overlay) {   /* the scene's card, to go out again afterwards */
		memcpy(scene_card, card, card_len);
		scene_len = card_len;
		lock();
		overlay = true;
		unlock();
	} else if (card_next_len == card_len && !memcmp(card, card_next, card_len)) {
		return;   /* the same again */
	}
	card_out();
}

void pad_overlay_end(void)
{
	if (!overlay) return;
	memcpy(card_next, scene_card, scene_len);
	card_next_len = scene_len;
	lock();
	overlay = false;
	unlock();
	card_force = false;
	card_out();   /* with its picture, or once it is taken */
}

void pad_picture_later(uint32_t ms)
{
	pic_asked = true;
	pic_at = to_ms_since_boot(get_absolute_time()) + ms;
	lock();
	card_held = true;
	unlock();
}

void pad_picture_none(void)
{
	pic_asked = false;
	lock();
	card_held = false;
	if (pic_len) card_force = true;
	pic_len = 0;
	unlock();
}

bool pad_picture_due(void)
{
	return pic_asked && (int32_t)(to_ms_since_boot(get_absolute_time()) - pic_at) >= 0;
}

static void put16(uint8_t *p, float v)
{
	float f = v * 8192.0f;
	int16_t i = (int16_t)(f > 32767.0f ? 32767.0f : f < -32768.0f ? -32768.0f : f);
	p[0] = (uint8_t)i;
	p[1] = (uint8_t)((uint16_t)i >> 8);
}

void pad_picture_take(const struct scope_dl *dl)
{
	pic_asked = false;
	lock();
	int n = dl->n < PIC_SHAPES ? dl->n : PIC_SHAPES;
	pic[0] = 0;
	pic[1] = (uint8_t)n;
	pic[2] = (uint8_t)(n >> 8);
	for (int i = 0; i < n; i++) {
		const struct scope_orbit *o = &dl->items[i];
		float cx, cy, rx, ry;
		uint8_t mask = o->mask;
		scope_orbit_shape(dl, o, &cx, &cy, &rx, &ry);
		if (SCOPE_MUX_SEL(o->mux) != SCOPE_MUX_COS && mask >= 1 && mask <= SCOPE_WIN_MAX) {
			/* a windowed line (scope_dl_window): only its lit middle, as a plain line */
			float k = sinf((float)mask * 3.14159265f / 32.0f);
			rx *= k;
			ry *= k;
			mask = 0xFF;
		}
		uint8_t *p = pic + 3 + 10 * i;
		put16(p, cx);
		put16(p + 2, cy);
		put16(p + 4, rx);
		put16(p + 6, ry);
		p[8] = o->mux;
		p[9] = mask;
	}
	pic_len = (uint16_t)(3 + 10 * n);
	card_held = false;
	if (!overlay) {   /* else it goes with the scene's card after the menu */
		card_pos = 0;
		card_dirty = card_len > 0;
		card_kick();
	}
	note("picture: %d shapes, card %u bytes", n, (unsigned)(card_len + pic_len));   /* under the lock: BTstack notes too */
	unlock();
}
