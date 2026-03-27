#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_http_server.h"
#include "driver/gpio.h"
#include "esp_timer.h"

#define EXAMPLE_ESP_WIFI_SSID      CONFIG_ESP_WIFI_SSID
#define EXAMPLE_ESP_WIFI_PASS      CONFIG_ESP_WIFI_PASSWORD
#define EXAMPLE_ESP_MAXIMUM_RETRY  CONFIG_ESP_MAXIMUM_RETRY
#define LED_PIN                    GPIO_NUM_26 

static EventGroupHandle_t s_wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1
static const char *TAG = "FirstApp_WiFi";
static int s_retry_num = 0;

extern const uint8_t index_html_start[] asm("_binary_index_html_start");
extern const uint8_t index_html_end[]   asm("_binary_index_html_end");

esp_timer_handle_t car_timer = NULL;

void timer_callback(void* arg) {
    gpio_set_level(LED_PIN, 0);
    ESP_LOGI(TAG, "==== HET GIO! XE DA DUNG ====");
}

esp_err_t set_timer_handler(httpd_req_t *req) {
    char buf[100];
    char param[32];
    size_t buf_len = httpd_req_get_url_query_len(req) + 1;
    
    if (buf_len > 1) {
        if (httpd_req_get_url_query_str(req, buf, buf_len) == ESP_OK) {
            if (httpd_query_key_value(buf, "s", param, sizeof(param)) == ESP_OK) {
                int sec = atoi(param);
                
                if (car_timer != NULL) {
                    esp_timer_stop(car_timer);
                    esp_timer_delete(car_timer);
                }

                gpio_set_level(LED_PIN, 1); 
                
                const esp_timer_create_args_t timer_args = { .callback = &timer_callback, .name = "car_off" };
                esp_timer_create(&timer_args, &car_timer);
                esp_timer_start_once(car_timer, (uint64_t)sec * 1000000);
                
                ESP_LOGI(TAG, "Nhan lenh tu Web: DA BAT XE, se TAT sau %d giay", sec);
            }
        }
    }
    httpd_resp_send(req, "OK!", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

esp_err_t stop_car_handler(httpd_req_t *req) {
    if (car_timer != NULL) {
        esp_timer_stop(car_timer);
    }
    gpio_set_level(LED_PIN, 0); 
    ESP_LOGI(TAG, "!!!! DA BONG NGAT DIEN KHAN CAP !!!!");
    httpd_resp_send(req, "STOPPED!", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

esp_err_t root_get_handler(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_send(req, (const char *)index_html_start, index_html_end - index_html_start);
    return ESP_OK;
}

void start_webserver() {
    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    if (httpd_start(&server, &config) == ESP_OK) {
        httpd_uri_t root = { .uri = "/", .method = HTTP_GET, .handler = root_get_handler };
        httpd_register_uri_handler(server, &root);
        
        httpd_uri_t timer = { .uri = "/set", .method = HTTP_GET, .handler = set_timer_handler };
        httpd_register_uri_handler(server, &timer);
        
        httpd_uri_t stop = { .uri = "/stop", .method = HTTP_GET, .handler = stop_car_handler };
        httpd_register_uri_handler(server, &stop);
        
        ESP_LOGI(TAG, "Web Server started!");
    }
}

static void event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < EXAMPLE_ESP_MAXIMUM_RETRY) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "Retry to connect to the AP");
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Got IP:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

void wifi_init_sta(void) {
    s_wifi_event_group = xEventGroupCreate();
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);
    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL, NULL);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &event_handler, NULL, NULL);

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = EXAMPLE_ESP_WIFI_SSID,
            .password = EXAMPLE_ESP_WIFI_PASS,
        },
    };
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    esp_wifi_start();

    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT, pdFALSE, pdFALSE, portMAX_DELAY);
    if (bits & WIFI_CONNECTED_BIT) {
        start_webserver();
    }
}

void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }
    gpio_reset_pin(LED_PIN);
    gpio_set_direction(LED_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_PIN, 0);
    wifi_init_sta();
}