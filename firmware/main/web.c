// SPDX-License-Identifier: AGPL-3.0-or-later
#include "web.h"
#include <string.h>
#include <stdatomic.h>
#include "bootloader_random.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "nvs_flash.h"

extern const unsigned char page[] asm("_binary_index_html_start");
extern const unsigned char page_end[] asm("_binary_index_html_end");
extern const unsigned char source[] asm("_binary_source_zip_start");
extern const unsigned char source_end[] asm("_binary_source_zip_end");
static httpd_handle_t server;
static bool started;
static atomic_bool joined, disconnected;
static atomic_uint received, replied;

static void connection(void *arg, esp_event_base_t base, int32_t event, void *data) {
    (void)arg; (void)base; (void)data;
    if(event==WIFI_EVENT_AP_STACONNECTED) joined=true;
    if(event==WIFI_EVENT_AP_STADISCONNECTED) disconnected=true;
}

web_status_t web_status(void) {
    return (web_status_t){joined,disconnected,received,replied};
}

static void wipe(void *data, size_t len) {
    volatile unsigned char *p=data;
    while (len--) *p++=0;
}

static esp_err_t handle(httpd_req_t *r) {
    char host[32];
    if (httpd_req_get_hdr_value_str(r,"Host",host,sizeof host)!=ESP_OK ||
        (strcmp(host,"192.168.4.1") && strcmp(host,"192.168.4.1:80"))) return ESP_FAIL;
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    httpd_resp_set_hdr(r,"X-Content-Type-Options","nosniff");
    httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
    if (r->method==HTTP_GET && !r->content_len) {
        if (!strcmp(r->uri,"/")) {
            httpd_resp_set_type(r,"text/html; charset=utf-8");
            return httpd_resp_send(r,(const char *)page,page_end-page);
        }
        if (!strcmp(r->uri,"/source.zip")) {
            httpd_resp_set_type(r,"application/zip");
            return httpd_resp_send(r,(const char *)source,source_end-source);
        }
    }
    // Fixed synthetic request only. A single HTTP task serializes access.
    static int64_t last;
    int64_t now=esp_timer_get_time();
    char marker[8];
    if (r->method!=HTTP_POST || strcmp(r->uri,"/echo") || r->content_len!=32 ||
        httpd_req_get_hdr_value_str(r,"X-PocketLTE",marker,sizeof marker)!=ESP_OK ||
        strcmp(marker,"1") || now-last<100000) return ESP_FAIL;
    last=now;
    char buf[32];
    for (int n=0;n<32;) {
        int count=httpd_req_recv(r,buf+n,32-n);
        if (count<=0) return ESP_FAIL;
        n+=count;
    }
    if (memcmp(buf,"PLAB",4) || memcmp(buf+16,"0000000000000000",16)) return ESP_FAIL;
    for (int i=4;i<16;i++) if (buf[i]<'0'||buf[i]>'9') return ESP_FAIL;
    httpd_resp_set_type(r,"text/plain");
    ++received;
    esp_err_t result=httpd_resp_send(r,buf,16);
    if(result==ESP_OK) ++replied;
    return result;
}

bool web_start(char password[21]) {
    // Exclusive mode, no ADC sampling or radio active before this point.
    static const char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    _Static_assert(sizeof alphabet==33,"five bits per character");
    unsigned char entropy[20];
    bootloader_random_enable();
    esp_fill_random(entropy,sizeof entropy);
    bootloader_random_disable();
    for(int i=0;i<20;i++) password[i]=alphabet[entropy[i]&31];
    password[20]=0;
    wipe(entropy,sizeof entropy);
    esp_log_level_set("*",ESP_LOG_NONE);
    if(nvs_flash_init()!=ESP_OK || esp_netif_init()!=ESP_OK ||
       esp_event_loop_create_default()!=ESP_OK) return false;
    esp_netif_t *ap=esp_netif_create_default_wifi_ap();
    esp_netif_ip_info_t ip;
    if(!ap || esp_netif_get_ip_info(ap,&ip)!=ESP_OK ||
       ip.ip.addr!=ESP_IP4TOADDR(192,168,4,1)) return false;
    wifi_init_config_t init=WIFI_INIT_CONFIG_DEFAULT();
    init.nvs_enable=0;
    if(esp_wifi_init(&init)!=ESP_OK || esp_wifi_set_storage(WIFI_STORAGE_RAM)!=ESP_OK ||
       esp_wifi_set_mode(WIFI_MODE_AP)!=ESP_OK) return false;
    if(esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,connection,NULL)!=ESP_OK)
        return false;
    wifi_config_t cfg={.ap={.ssid="POCKETLTE",.ssid_len=9,.channel=1,.max_connection=1,
                            .authmode=WIFI_AUTH_WPA2_PSK}};
    memcpy(cfg.ap.password,password,20);
    esp_err_t rc=esp_wifi_set_config(WIFI_IF_AP,&cfg);
    wipe(&cfg,sizeof cfg);
    if(rc!=ESP_OK || esp_wifi_start()!=ESP_OK) return false;
    started=true;
    httpd_config_t http=HTTPD_DEFAULT_CONFIG();
    http.max_open_sockets=3;
    http.lru_purge_enable=true;
    http.recv_wait_timeout=2;
    http.send_wait_timeout=2;
    if(httpd_start(&server,&http)!=ESP_OK) return false;
    const httpd_uri_t routes[]={
        {.uri="/",.method=HTTP_GET,.handler=handle},
        {.uri="/source.zip",.method=HTTP_GET,.handler=handle},
        {.uri="/echo",.method=HTTP_POST,.handler=handle}
    };
    for (unsigned i=0;i<3;i++)
        if(httpd_register_uri_handler(server,&routes[i])!=ESP_OK) return false;
    return true;
}

void web_stop(char password[21]) {
    wipe(password,21);
    if(started) esp_wifi_stop();
    esp_restart();
}
