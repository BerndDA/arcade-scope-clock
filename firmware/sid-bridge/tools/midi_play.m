/*
 * Plays MIDI files on the SID bridge over Bluetooth (macOS; make midi FILE=song.mid). It finds
 * the bridge by its MIDI service, no set-up in Audio MIDI Setup needed, and sends what any
 * BLE-MIDI sender would. Ctrl+C stops.
 */
#import <CoreBluetooth/CoreBluetooth.h>
#import <Foundation/Foundation.h>
#include <signal.h>
#include "smf.h"

static volatile sig_atomic_t stop;
static void on_signal(int s) { (void)s; stop = 1; }

static void die(NSString *t) { fprintf(stderr, "%s\n", t.UTF8String); exit(1); }

@interface Player : NSObject <CBCentralManagerDelegate, CBPeripheralDelegate>
@end

@implementation Player {
	CBCentralManager *central;
	CBPeripheral *bridge;
	CBCharacteristic *midi;
	CBUUID *service, *value;
	NSArray<NSString *> *files;
	NSUInteger file;
	struct smf_event *ev;
	int n, at;
	uint64_t t0, start;        /* us: the connection's clock, this file's start */
	dispatch_source_t timer;
	BOOL ending;
}

static uint64_t now_us(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000; }

- (instancetype)initWithFiles:(NSArray<NSString *> *)f
{
	self = [super init];
	files = f;
	service = [CBUUID UUIDWithString:@"03B80E5A-EDE8-4B33-A751-6CE34EC4C700"];
	value = [CBUUID UUIDWithString:@"7772E5DB-3868-4112-A1A9-F2669D106BF3"];
	central = [[CBCentralManager alloc] initWithDelegate:self queue:dispatch_get_main_queue()];
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 20 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
		if (!self->midi) die(@"No SID bridge found. Is it on, and not connected to something else (a phone)?");
	});
	return self;
}

- (void)centralManagerDidUpdateState:(CBCentralManager *)c
{
	if (c.state == CBManagerStateUnauthorized)
		die(@"No permission for Bluetooth: System Settings, Privacy & Security, Bluetooth: allow this terminal.");
	if (c.state == CBManagerStatePoweredOff) die(@"Bluetooth is off.");
	if (c.state != CBManagerStatePoweredOn) return;
	/* Connected to the Mac already (Audio MIDI Setup)? Then it doesn't advertise */
	for (CBPeripheral *p in [c retrieveConnectedPeripheralsWithServices:@[service]])
		if ([p.name isEqualToString:@"SID bridge"]) { [self use:p]; return; }
	printf("Looking for the SID bridge ...\n");
	[c scanForPeripheralsWithServices:@[service] options:nil];
}

- (void)use:(CBPeripheral *)p
{
	bridge = p;
	p.delegate = self;
	[central stopScan];
	[central connectPeripheral:p options:nil];
}

- (void)centralManager:(CBCentralManager *)c didDiscoverPeripheral:(CBPeripheral *)p
     advertisementData:(NSDictionary *)d RSSI:(NSNumber *)rssi
{
	NSString *name = d[CBAdvertisementDataLocalNameKey] ?: p.name;
	if (bridge || ![name isEqualToString:@"SID bridge"]) return;   /* other MIDI instruments */
	printf("Found it (%d dBm).\n", rssi.intValue);
	[self use:p];
}

- (void)centralManager:(CBCentralManager *)c didConnectPeripheral:(CBPeripheral *)p { [p discoverServices:@[service]]; }
- (void)centralManager:(CBCentralManager *)c didFailToConnectPeripheral:(CBPeripheral *)p error:(NSError *)e
{
	die([NSString stringWithFormat:@"Can't connect: %@", e.localizedDescription]);
}
- (void)centralManager:(CBCentralManager *)c didDisconnectPeripheral:(CBPeripheral *)p error:(NSError *)e
{
	if (ending) exit(0);
	die(@"The connection is gone.");
}

- (void)peripheral:(CBPeripheral *)p didDiscoverServices:(NSError *)e
{
	for (CBService *s in p.services) [p discoverCharacteristics:@[value] forService:s];
}

- (void)peripheral:(CBPeripheral *)p didDiscoverCharacteristicsForService:(CBService *)s error:(NSError *)e
{
	if (midi || !s.characteristics.count) return;
	midi = s.characteristics[0];
	t0 = now_us();
	[self nextFile];
	timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, DISPATCH_TIMER_STRICT, dispatch_get_main_queue());
	dispatch_source_set_timer(timer, DISPATCH_TIME_NOW, 5 * NSEC_PER_MSEC, NSEC_PER_MSEC);
	dispatch_source_set_event_handler(timer, ^{ [self tick]; });
	dispatch_resume(timer);
}

- (void)nextFile
{
	while (file < files.count) {
		NSString *f = files[file++];
		free(ev);
		at = 0;
		ev = smf_load(f.fileSystemRepresentation, &n);
		if (ev && n) {
			printf("%s (%d:%02d)\n", f.lastPathComponent.UTF8String, (int)(ev[n - 1].us / 60000000), (int)(ev[n - 1].us / 1000000 % 60));
			[self silence];
			start = now_us() + 500000;
			return;
		}
		fprintf(stderr, "%s: not a MIDI file\n", f.UTF8String);
	}
	ending = YES;
}

/* All notes off and the controllers back on every channel: the next file starts clean */
- (void)silence
{
	uint32_t ms = (uint32_t)((now_us() - t0) / 1000);
	for (int c = 0; c < 16; c += 4) {
		uint8_t b[64], k = 0;
		b[k++] = 0x80 | (ms >> 7 & 0x3F);
		for (int i = c; i < c + 4; i++) {
			const uint8_t m[][3] = {{0xB0, 123, 0}, {0xB0, 121, 0}, {0xB0, 7, 100}};
			for (int j = 0; j < 3 && k + 4 <= 20; j++) {   /* 20 bytes always fit */
				b[k++] = 0x80 | (ms & 0x7F);
				b[k++] = m[j][0] | (uint8_t)i;
				b[k++] = m[j][1];
				b[k++] = m[j][2];
			}
			[bridge writeValue:[NSData dataWithBytes:b length:k] forCharacteristic:midi type:CBCharacteristicWriteWithoutResponse];
			k = 1;
		}
	}
}

- (void)tick
{
	if (stop && !ending) {
		[self silence];
		ending = YES;
	}
	if (ending) {
		dispatch_source_cancel(timer);
		dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 700 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
			[self->central cancelPeripheralConnection:self->bridge];
		});
		return;
	}
	uint64_t now = now_us();
	NSUInteger max = MIN([bridge maximumWriteValueLengthForType:CBCharacteristicWriteWithoutResponse], 180u);
	while (at < n && start + ev[at].us <= now && bridge.canSendWriteWithoutResponse) {
		uint8_t b[200];
		NSUInteger k = 0;
		uint32_t first = (uint32_t)((start + ev[at].us - t0) / 1000);
		b[k++] = 0x80 | (first >> 7 & 0x3F);
		while (at < n && start + ev[at].us <= now && k + 4 <= max) {
			uint32_t ms = (uint32_t)((start + ev[at].us - t0) / 1000);
			if (ms - first > 100) break;          /* the low 7 bits may wrap once only */
			b[k++] = 0x80 | (ms & 0x7F);
			b[k++] = ev[at].status;
			b[k++] = ev[at].d1;
			if ((ev[at].status & 0xE0) != 0xC0) b[k++] = ev[at].d2;
			at++;
		}
		[bridge writeValue:[NSData dataWithBytes:b length:k] forCharacteristic:midi type:CBCharacteristicWriteWithoutResponse];
	}
	if (at >= n && now > start + ev[n - 1].us + 1500000) [self nextFile];
}
@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		NSMutableArray *f = [NSMutableArray array];
		for (int i = 1; i < argc; i++) [f addObject:@(argv[i])];
		if (!f.count) die(@"usage: midi_play file.mid ...");
		setlinebuf(stdout);
		signal(SIGINT, on_signal);
		signal(SIGTERM, on_signal);
		Player *p = [[Player alloc] initWithFiles:f];
		(void)p;
		[[NSRunLoop mainRunLoop] run];
	}
}
