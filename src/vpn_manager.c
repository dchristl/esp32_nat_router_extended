#include "vpn_manager.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "esp_log.h"
#include "esp_sntp.h"
#include "esp_wireguard.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/ip4_addr.h"
#include "nvs.h"
#include "router_globals.h"
#include "urihandler/helper.h"

static const char *TAG = "VPN";

int32_t vpn_enabled;
int32_t vpn_killswitch = 1;
int32_t vpn_route_all = 1;
bool vpn_connected;

static int32_t vpn_port = 51820;
static int32_t vpn_keepalive;
static int32_t vpn_mtu = 1420;
static char *vpn_private_key;
static char *vpn_public_key;
static char *vpn_preshared_key;
static char *vpn_endpoint;
static char *vpn_address;
static char *vpn_netmask;
static char *vpn_dns;
static wireguard_config_t wireguard_config = ESP_WIREGUARD_CONFIG_DEFAULT();
static wireguard_ctx_t wireguard_context;
static bool wireguard_initialized;
static volatile bool connect_pending;

static void replace_string(char **destination, char *value)
{
    free(*destination);
    *destination = value;
}

static void load_string(const char *key, char **value)
{
    char *loaded = NULL;
    get_config_param_str((char *)key, &loaded);
    replace_string(value, loaded);
}

static void save_string(nvs_handle_t nvs, const char *key, const char *value)
{
    if (value != NULL && value[0] != '\0')
    {
        ESP_ERROR_CHECK(nvs_set_str(nvs, key, value));
    }
    else
    {
        nvs_erase_key(nvs, key);
    }
}

void vpn_load_config(void)
{
    get_config_param_int("vpn_enabled", &vpn_enabled);
    get_config_param_int("vpn_killswitch", &vpn_killswitch);
    get_config_param_int("vpn_route_all", &vpn_route_all);
    get_config_param_int("vpn_port", &vpn_port);
    get_config_param_int("vpn_keepalive", &vpn_keepalive);
    get_config_param_int("vpn_mtu", &vpn_mtu);

    if (vpn_killswitch != 0 && vpn_killswitch != 1)
        vpn_killswitch = 1;
    if (vpn_route_all != 0 && vpn_route_all != 1)
        vpn_route_all = 1;
    if (vpn_port <= 0 || vpn_port > 65535)
        vpn_port = 51820;
    if (vpn_keepalive < 0 || vpn_keepalive > 65535)
        vpn_keepalive = 0;
    if (vpn_mtu < 1280 || vpn_mtu > 1420)
        vpn_mtu = 1420;

    load_string("vpn_private_key", &vpn_private_key);
    load_string("vpn_public_key", &vpn_public_key);
    load_string("vpn_preshared_key", &vpn_preshared_key);
    load_string("vpn_endpoint", &vpn_endpoint);
    load_string("vpn_address", &vpn_address);
    load_string("vpn_netmask", &vpn_netmask);
    load_string("vpn_dns", &vpn_dns);
}

esp_err_t vpn_apply_form(char *body)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(PARAM_NAMESPACE, NVS_READWRITE, &nvs);
    if (err != ESP_OK)
        return err;

    char value[256];
    readUrlParameterIntoBuffer(body, "enabled", value, sizeof(value));
    vpn_enabled = strcmp(value, "on") == 0 ? 1 : 0;
    readUrlParameterIntoBuffer(body, "killswitch", value, sizeof(value));
    vpn_killswitch = strcmp(value, "on") == 0 ? 1 : 0;
    readUrlParameterIntoBuffer(body, "route_all", value, sizeof(value));
    vpn_route_all = strcmp(value, "on") == 0 ? 1 : 0;

    char *string_keys[] = {
        "vpn_private_key", "vpn_public_key", "vpn_preshared_key",
        "vpn_endpoint", "vpn_address", "vpn_netmask", "vpn_dns"};
    for (size_t i = 0; i < sizeof(string_keys) / sizeof(string_keys[0]); i++)
    {
        readUrlParameterIntoBuffer(body, string_keys[i], value, sizeof(value));
        save_string(nvs, string_keys[i], value);
    }

    readUrlParameterIntoBuffer(body, "vpn_port", value, sizeof(value));
    vpn_port = strtol(value, NULL, 10);
    readUrlParameterIntoBuffer(body, "vpn_keepalive", value, sizeof(value));
    vpn_keepalive = strtol(value, NULL, 10);
    readUrlParameterIntoBuffer(body, "vpn_mtu", value, sizeof(value));
    vpn_mtu = strtol(value, NULL, 10);

    if (vpn_port <= 0 || vpn_port > 65535 || vpn_keepalive < 0 ||
        vpn_keepalive > 65535 || vpn_mtu < 1280 || vpn_mtu > 1420)
    {
        nvs_close(nvs);
        return ESP_ERR_INVALID_ARG;
    }

    ESP_ERROR_CHECK(nvs_set_i32(nvs, "vpn_enabled", vpn_enabled));
    ESP_ERROR_CHECK(nvs_set_i32(nvs, "vpn_killswitch", vpn_killswitch));
    ESP_ERROR_CHECK(nvs_set_i32(nvs, "vpn_route_all", vpn_route_all));
    ESP_ERROR_CHECK(nvs_set_i32(nvs, "vpn_port", vpn_port));
    ESP_ERROR_CHECK(nvs_set_i32(nvs, "vpn_keepalive", vpn_keepalive));
    ESP_ERROR_CHECK(nvs_set_i32(nvs, "vpn_mtu", vpn_mtu));
    err = nvs_commit(nvs);
    nvs_close(nvs);
    if (err == ESP_OK)
        vpn_load_config();
    return err;
}

static char *trim(char *value)
{
    while (isspace((unsigned char)*value))
        value++;
    char *end = value + strlen(value);
    while (end > value && isspace((unsigned char)end[-1]))
        *--end = '\0';
    return value;
}

static bool prefix_to_netmask(const char *prefix, char *netmask, size_t size)
{
    char *end;
    long bits = strtol(prefix, &end, 10);
    if (*prefix == '\0' || *end != '\0' || bits < 0 || bits > 32)
        return false;
    uint32_t mask = bits == 0 ? 0 : 0xffffffffu << (32 - bits);
    snprintf(netmask, size, "%u.%u.%u.%u",
             (unsigned)(mask >> 24), (unsigned)(mask >> 16) & 255,
             (unsigned)(mask >> 8) & 255, (unsigned)mask & 255);
    return true;
}

esp_err_t vpn_import_config(const char *text)
{
    char *copy = strdup(text);
    if (copy == NULL)
        return ESP_ERR_NO_MEM;

    char private_key[128] = {0}, public_key[128] = {0}, preshared_key[128] = {0};
    char endpoint[256] = {0}, address[64] = {0}, netmask[32] = {0}, dns[64] = {0};
    int port = 51820, keepalive = 0, mtu = 1420, route_all = 0;
    bool peer_section = false;

    for (char *line = strtok(copy, "\r\n"); line != NULL; line = strtok(NULL, "\r\n"))
    {
        line = trim(line);
        if (*line == '\0' || *line == '#')
            continue;
        if (*line == '[')
        {
            peer_section = strcasecmp(line, "[Peer]") == 0;
            continue;
        }
        char *separator = strchr(line, '=');
        if (separator == NULL)
            continue;
        *separator++ = '\0';
        char *key = trim(line);
        char *value = trim(separator);
        if (!peer_section && strcmp(key, "PrivateKey") == 0)
            strlcpy(private_key, value, sizeof(private_key));
        else if (!peer_section && strcmp(key, "Address") == 0)
        {
            char *slash = strchr(value, '/');
            if (slash != NULL)
            {
                *slash++ = '\0';
                strlcpy(address, value, sizeof(address));
                if (!prefix_to_netmask(slash, netmask, sizeof(netmask)))
                    goto invalid;
            }
        }
        else if (!peer_section && strcmp(key, "DNS") == 0)
            strlcpy(dns, value, sizeof(dns));
        else if (!peer_section && strcmp(key, "MTU") == 0)
            mtu = strtol(value, NULL, 10);
        else if (peer_section && strcmp(key, "PublicKey") == 0)
            strlcpy(public_key, value, sizeof(public_key));
        else if (peer_section && strcmp(key, "PresharedKey") == 0)
            strlcpy(preshared_key, value, sizeof(preshared_key));
        else if (peer_section && strcmp(key, "Endpoint") == 0)
        {
            char *colon = strrchr(value, ':');
            if (colon != NULL && strchr(value, ']') == NULL)
            {
                *colon++ = '\0';
                strlcpy(endpoint, value, sizeof(endpoint));
                port = strtol(colon, NULL, 10);
            }
            else
            {
                strlcpy(endpoint, value, sizeof(endpoint));
            }
        }
        else if (peer_section && strcmp(key, "PersistentKeepalive") == 0)
            keepalive = strtol(value, NULL, 10);
        else if (peer_section && strcmp(key, "AllowedIPs") == 0)
            route_all = strstr(value, "0.0.0.0/0") != NULL;
    }

    if (private_key[0] == '\0' || public_key[0] == '\0' ||
        endpoint[0] == '\0' || address[0] == '\0' ||
        netmask[0] == '\0' || mtu < 1280 || mtu > 1420)
        goto invalid;

    nvs_handle_t nvs;
    if (nvs_open(PARAM_NAMESPACE, NVS_READWRITE, &nvs) != ESP_OK)
        goto invalid;
    save_string(nvs, "vpn_private_key", private_key);
    save_string(nvs, "vpn_public_key", public_key);
    save_string(nvs, "vpn_preshared_key", preshared_key);
    save_string(nvs, "vpn_endpoint", endpoint);
    save_string(nvs, "vpn_address", address);
    save_string(nvs, "vpn_netmask", netmask);
    save_string(nvs, "vpn_dns", dns);
    nvs_set_i32(nvs, "vpn_port", port);
    nvs_set_i32(nvs, "vpn_keepalive", keepalive);
    nvs_set_i32(nvs, "vpn_mtu", mtu);
    nvs_set_i32(nvs, "vpn_route_all", route_all);
    nvs_set_i32(nvs, "vpn_enabled", 1);
    esp_err_t err = nvs_commit(nvs);
    nvs_close(nvs);
    free(copy);
    if (err == ESP_OK)
        vpn_load_config();
    return err;

invalid:
    free(copy);
    return ESP_ERR_INVALID_ARG;
}

esp_err_t vpn_connect(void)
{
    if (!vpn_enabled || vpn_private_key == NULL || vpn_public_key == NULL ||
        vpn_endpoint == NULL || vpn_address == NULL)
        return ESP_ERR_INVALID_ARG;

    wireguard_config = (wireguard_config_t)ESP_WIREGUARD_CONFIG_DEFAULT();
    wireguard_config.private_key = vpn_private_key;
    wireguard_config.public_key = vpn_public_key;
    wireguard_config.preshared_key = vpn_preshared_key;
    wireguard_config.allowed_ip = vpn_address;
    wireguard_config.allowed_ip_mask = vpn_netmask != NULL ? vpn_netmask : "255.255.255.0";
    wireguard_config.endpoint = vpn_endpoint;
    wireguard_config.port = vpn_port;
    wireguard_config.persistent_keepalive = vpn_keepalive;
    wireguard_config.netif_key = "WIFI_STA_DEF";

    if (!wireguard_initialized)
    {
        memset(&wireguard_context, 0, sizeof(wireguard_context));
        esp_err_t err = esp_wireguard_init(&wireguard_config, &wireguard_context);
        if (err != ESP_OK)
            return err;
        wireguard_initialized = true;
    }

    esp_err_t err = esp_wireguard_connect(&wireguard_context);
    if (err != ESP_OK)
        return err;
    if (vpn_route_all)
        esp_wireguard_set_default(&wireguard_context);
    vpn_connected = true;
    ESP_LOGI(TAG, "WireGuard connected%s", vpn_route_all ? " (full tunnel)" : " (split tunnel)");
    return ESP_OK;
}

void vpn_disconnect(void)
{
    vpn_connected = false;
    if (wireguard_initialized)
    {
        esp_wireguard_disconnect(&wireguard_context);
        wireguard_initialized = false;
        memset(&wireguard_context, 0, sizeof(wireguard_context));
    }
}

bool vpn_is_connected(void)
{
    return vpn_connected && wireguard_initialized &&
           esp_wireguardif_peer_is_up(&wireguard_context) == ESP_OK;
}

static void vpn_connect_task(void *arg)
{
    (void)arg;
    if (!esp_sntp_enabled())
    {
        esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
        esp_sntp_setservername(0, "pool.ntp.org");
        esp_sntp_init();
    }
    for (int i = 0; i < 60; i++)
    {
        time_t now;
        time(&now);
        if (now > 1577836800)
            break;
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    esp_err_t err = vpn_connect();
    if (err != ESP_OK)
        ESP_LOGE(TAG, "WireGuard connection failed: %s", esp_err_to_name(err));
    connect_pending = false;
    vTaskDelete(NULL);
}

bool vpn_connect_task_start(void)
{
    if (connect_pending || !vpn_enabled)
        return false;
    connect_pending = true;
    if (xTaskCreate(vpn_connect_task, "vpn_connect", 4096, NULL, 5, NULL) != pdPASS)
    {
        connect_pending = false;
        return false;
    }
    return true;
}
