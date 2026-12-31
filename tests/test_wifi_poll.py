"""Run production polling code against a deterministic clock and mocked IDF calls."""
import subprocess,tempfile
from pathlib import Path
d=Path(__file__).resolve().parents[1]/'main'
s=(d/'provision.c').read_text()
source=('''
#include "provision.h"
#include "wifi_profiles.h"
#include <assert.h>
#include <stdio.h>
#define ESP_LOGI(...)
#define ESP_LOGW(...)
#define ESP_OK 0
#define IP_READY 1
#define RETRY 2
typedef unsigned EventBits_t;
typedef int wifi_ap_record_t;
typedef struct {struct {unsigned addr;}ip;} esp_netif_ip_info_t;
static network_t saved,trial;
static WifiProfiles profiles;
static unsigned attempt,flags,opened,writes,fail;
static bool stored,confirmed,boot_check,running;
static net_phase_t phase;
static int64_t deadline,retry_at,first_try,clock_ms;
static int64_t ms(void){return clock_ms;}
static void stop_radio(void){flags=0;confirmed=running=false;retry_at=0;}
static bool start_sta(const network_t *n){stop_radio();running=true;return true;}
static void net_open_mock(void){opened++;phase=NET_PORTAL;}
#define net_open net_open_mock
#define end_ble()
#define close_portal() stop_radio()
#define ble_setup_saved(a,b)
#define xQueueReceive(a,b,c) 0
#define xEventGroupGetBits(e) flags
#define xEventGroupClearBits(e,b) (flags&=~(b))
#define esp_wifi_connect() 0
#define nvs_handle_t unsigned
#define esp_err_t int
#define nvs_open(...) 0
#define nvs_set_blob(...) (++writes,fail)
#define nvs_commit(...) 0
#define nvs_close(h)
static bool joined(const network_t *n,wifi_ap_record_t *ap,esp_netif_ip_info_t *info){return true;}
'''+s[s.index('static bool persist'):s.index('static void load_saved')]+s[s.index('static void try_profile'):s.index('static bool joined')]+s[s.index('static void restore'):s.index('void net_open')]+s[s.index('bool net_poll'):]+'''
static void tick(int ms){clock_ms+=ms;net_poll();}
int main(void){
 for(int i=3;i>=1;i--){network_t n={0};n.ssid[0]='0'+i;profiles_promote(&profiles,&n);}
 saved=profiles.entry[0];stored=boot_check=true;try_profile(0);
 tick(17999);assert(!attempt);tick(1);assert(attempt==1);
 flags=IP_READY;tick(1);assert(confirmed && !boot_check && saved.ssid[0]=='2' && writes==1);
 tick(10000);assert(writes==1);
 flags=RETRY;tick(1);tick(18000);assert(attempt==1);
 tick(18000);assert(attempt==2);tick(18000);assert(!attempt && !opened);
 flags=IP_READY;tick(1);assert(writes==1);
 assert(net_select(2));tick(25001);assert(phase==NET_ERROR && saved.ssid[0]=='2');
 tick(4600);assert(phase==NET_NORMAL);
 assert(net_select(2));fail=1;flags=IP_READY;tick(1);assert(phase==NET_ERROR && saved.ssid[0]=='2');
 tick(4600);fail=0;assert(net_select(1));flags=IP_READY;tick(1);
 assert(phase==NET_SAVED && saved.ssid[0]=='1');tick(6100);
 boot_check=true;try_profile(0);tick(18000);tick(18000);tick(18000);assert(opened==1);
 puts("PASS: boot, fallback, promotion, loss, wraparound, timeout, NVS failure, manual switch, portal");
}
''')

with tempfile.TemporaryDirectory() as temp:
    file=Path(temp)/'simulation.c'
    file.write_text(source)
    binary=Path(temp)/'simulation'
    subprocess.run(['cc','-I',str(d),str(file),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
