#include "handler.h"
#include "timer.h"
#include "helper.h"

#include <sys/param.h>
#include <timer.h>
#include <errno.h>
#include <stdlib.h>

#include "nvs.h"
#include "cmd_nvs.h"
#include "router_globals.h"
#include "esp_wifi.h"

static const char *TAG = "ApplyHandler";

void setApByQuery(char *urlContent, nvs_handle_t nvs)
{
    size_t contentLength = 600; //passwords are max 64 characters, but special characters (i.e € = 9 character) are a lot more url encoded 
    char param[contentLength];
    readUrlParameterIntoBuffer(urlContent, "ap_ssid", param, contentLength);
    ESP_ERROR_CHECK(nvs_set_str(nvs, "ap_ssid", param));
    readUrlParameterIntoBuffer(urlContent, "ap_password", param, contentLength);
    if (strlen(param) < 8)
    {
        nvs_erase_key(nvs, "ap_passwd");
    }
    else
    {
        ESP_ERROR_CHECK(nvs_set_str(nvs, "ap_passwd", param));
    }

    readUrlParameterIntoBuffer(urlContent, "ssid_hidden", param, contentLength);
    if (strcmp(param, "on") == 0)
    {
        ESP_LOGI(TAG, "AP-SSID should be hidden.");
        ESP_ERROR_CHECK(nvs_set_i32(nvs, "ssid_hidden", 1));
    }
    else
    {
        nvs_erase_key(nvs, "ssid_hidden");
    }
}

void setStaByQuery(char *urlContent, nvs_handle_t nvs)
{

    size_t contentLength = 600;
    char param[contentLength];
    readUrlParameterIntoBuffer(urlContent, "ssid", param, contentLength);
    ESP_ERROR_CHECK(nvs_set_str(nvs, "ssid", param));
    readUrlParameterIntoBuffer(urlContent, "password", param, contentLength);
    ESP_ERROR_CHECK(nvs_set_str(nvs, "passwd", param));
}
void setWpa2(char *urlContent, nvs_handle_t nvs)
{
    size_t contentLength = strlen(urlContent);
    char param[contentLength];
    readUrlParameterIntoBuffer(urlContent, "sta_identity", param, contentLength);
    if (strlen(param) > 0)
    {
        ESP_LOGI(TAG, "WPA2 Identity set to '%s'", param);
        ESP_ERROR_CHECK(nvs_set_str(nvs, "sta_identity", param));
    }
    else
    {
        ESP_LOGI(TAG, "WPA2 Identity will be deleted");
        nvs_erase_key(nvs, "sta_identity");
    }

    readUrlParameterIntoBuffer(urlContent, "sta_user", param, contentLength);

    if (strlen(param) > 0)
    {
        ESP_LOGI(TAG, "WPA2 user set to '%s'", param);
        ESP_ERROR_CHECK(nvs_set_str(nvs, "sta_user", param));
    }
    else
    {
        ESP_LOGI(TAG, "WPA2 user will be deleted");
        nvs_erase_key(nvs, "sta_user");
    }
    readUrlParameterIntoBuffer(urlContent, "cer", param, contentLength);

    if (strlen(param) > 0)
    {
        nvs_erase_key(nvs, "cer"); // do not double size in nvs
        ESP_LOGI(TAG, "Certificate with size %d set", strlen(param));
        ESP_ERROR_CHECK(nvs_set_blob(nvs, "cer", param, contentLength));
    }
    else
    {
        ESP_LOGI(TAG, "Certificate will be deleted");
        nvs_erase_key(nvs, "cer");
    }
}

void applyApStaConfig(char *buf)
{
    nvs_handle_t nvs;
    ESP_ERROR_CHECK(nvs_open(PARAM_NAMESPACE, NVS_READWRITE, &nvs));
    setApByQuery(buf, nvs);
    setStaByQuery(buf, nvs);
    setWpa2(buf, nvs);
    ESP_ERROR_CHECK(nvs_commit(nvs));
    nvs_close(nvs);
}

void eraseNvs()
{
    ESP_LOGW(TAG, "Erasing %s", PARAM_NAMESPACE);
    int argc = 2;
    char *argv[argc];
    argv[0] = "erase_namespace";
    argv[1] = PARAM_NAMESPACE;
    erase_ns(argc, argv);
}

void setDNSToDefault(nvs_handle_t *nvs)
{
    nvs_erase_key(*nvs, "custom_dns");
    ESP_LOGI(TAG, "DNS set to default (uplink network)");
}

void setMACToDefault(nvs_handle_t *nvs)
{
    nvs_erase_key(*nvs, "custom_mac");
    ESP_LOGI(TAG, "MAC set to default");
}

bool str2mac(const char *mac)
{
    uint8_t values[6] = {0};
    if (6 == sscanf(mac, "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx", &values[0], &values[1], &values[2], &values[3], &values[4], &values[5]))
    {
        return true;
    }
    else
    {
        return false;
    }
}

char *getRedirectUrl(httpd_req_t *req)
{
    char host[64] = {0};
    char *defaultIP = NULL;
    const char *redirectHost = host;

    if (httpd_req_get_hdr_value_str(req, "Host", host, sizeof(host)) != ESP_OK)
    {
        ESP_LOGW(TAG, "Host header missing or too long; using the default AP address");
        host[0] = '\0';
    }
    ESP_LOGI(TAG, "Host of request is '%s'", host);

    if (strcmp(host, DEFAULT_AP_IP_CLASS_A) == 0 || strcmp(host, DEFAULT_AP_IP_CLASS_B) == 0 || strcmp(host, DEFAULT_AP_IP_CLASS_C) == 0 || host[0] == '\0')
    {
        defaultIP = getDefaultIPByNetmask();
        if (defaultIP == NULL)
        {
            return NULL;
        }
        redirectHost = defaultIP;
    }

    size_t urlLength = strlen("http://") + strlen(redirectHost) + 1;
    char *str = malloc(urlLength);
    if (str != NULL)
    {
        snprintf(str, urlLength, "http://%s", redirectHost);
    }
    free(defaultIP);
    return str;
}

void applyAdvancedConfig(char *buf)
{
    ESP_LOGI(TAG, "Applying advanced config");
    nvs_handle_t nvs;
    nvs_open(PARAM_NAMESPACE, NVS_READWRITE, &nvs);

    size_t contentLength = 250;
    char param[contentLength];
    readUrlParameterIntoBuffer(buf, "keepalive", param, contentLength);

    if (strlen(param) > 0)
    {
        ESP_LOGI(TAG, "keep alive will be enabled");
        ESP_ERROR_CHECK(nvs_set_i32(nvs, "keep_alive", 1));
    }
    else
    {
        ESP_LOGI(TAG, "keep alive will be disabled");
        ESP_ERROR_CHECK(nvs_set_i32(nvs, "keep_alive", 0));
    }

    readUrlParameterIntoBuffer(buf, "ledenabled", param, contentLength);
    if (strlen(param) > 0)
    {
        ESP_LOGI(TAG, "ON Board LED will be enabled");
        ESP_ERROR_CHECK(nvs_set_i32(nvs, "led_disabled", 0));
    }
    else
    {
        ESP_LOGI(TAG, "ON Board LED will be disabled");
        ESP_ERROR_CHECK(nvs_set_i32(nvs, "led_disabled", 1));
    }

    readUrlParameterIntoBuffer(buf, "led_gpio", param, contentLength);
    if (strlen(param) == 0)
    {
        ESP_LOGI(TAG, "Using default LED GPIO");
        nvs_erase_key(nvs, "led_gpio");
    }
    else
    {
        char *end = NULL;
        errno = 0;
        long led_gpio = strtol(param, &end, 10);
        if (errno == 0 && end != param && *end == '\0' && led_gpio >= 0 && led_gpio <= 48)
        {
            ESP_LOGI(TAG, "Setting LED GPIO to %ld", led_gpio);
            ESP_ERROR_CHECK(nvs_set_i32(nvs, "led_gpio", (int32_t)led_gpio));
        }
        else
        {
            ESP_LOGW(TAG, "Ignoring invalid LED GPIO value: %s", param);
        }
    }

    readUrlParameterIntoBuffer(buf, "reboot_after_hours", param, contentLength);
    if (strlen(param) == 0)
    {
        ESP_LOGI(TAG, "Scheduled restart disabled");
        nvs_erase_key(nvs, "reboot_after_hours");
    }
    else
    {
        char *end = NULL;
        errno = 0;
        long reboot_after_hours = strtol(param, &end, 10);
        if (errno == 0 && end != param && *end == '\0' && reboot_after_hours >= 0 && reboot_after_hours <= 720)
        {
            ESP_LOGI(TAG, "Scheduled restart set to %ld hours", reboot_after_hours);
            ESP_ERROR_CHECK(nvs_set_i32(nvs, "reboot_after_hours", (int32_t)reboot_after_hours));
        }
        else
        {
            ESP_LOGW(TAG, "Ignoring invalid scheduled restart value: %s", param);
        }
    }

    readUrlParameterIntoBuffer(buf, "natenabled", param, contentLength);
    if (strlen(param) > 0)
    {
        ESP_LOGI(TAG, "NAT will be enabled");
        ESP_ERROR_CHECK(nvs_set_i32(nvs, "nat_disabled", 0));
    }
    else
    {
        ESP_LOGI(TAG, "NAT will be disabled");
        ESP_ERROR_CHECK(nvs_set_i32(nvs, "nat_disabled", 1));
    }

    readUrlParameterIntoBuffer(buf, "wsenabled", param, contentLength);
    if (strlen(param) == 0)
    {
        ESP_LOGI(TAG, "Webserver will be disabled");
        ESP_ERROR_CHECK(nvs_set_i32(nvs, "lock", 1));
    }

    readUrlParameterIntoBuffer(buf, "custommac", param, contentLength);
    if (strlen(param) > 0)
    {
        char macaddress[contentLength];
        readUrlParameterIntoBuffer(buf, "macaddress", macaddress, contentLength);
        if (strcmp("random", param) == 0)
        {
            ESP_LOGI(TAG, "MAC address set to random");
            ESP_ERROR_CHECK(nvs_set_str(nvs, "custom_mac", param));
        }
        else if (strlen(macaddress) > 0)
        {
            int success = str2mac(macaddress);
            if (success)
            {
                ESP_LOGI(TAG, "MAC address set to: %s", macaddress);
                ESP_ERROR_CHECK(nvs_set_str(nvs, "custom_mac", macaddress));
            }
            else
            {
                ESP_LOGI(TAG, "MAC address '%s' is invalid", macaddress);
                setMACToDefault(&nvs);
            }
        }
        else
        {
            setMACToDefault(&nvs);
        }
    }
    readUrlParameterIntoBuffer(buf, "dns", param, contentLength);
    if (strlen(param) > 0)
    {
        if (strcmp(param, "custom") == 0)
        {
            char customDnsParam[contentLength];
            readUrlParameterIntoBuffer(buf, "dnsip", customDnsParam, contentLength);
            if (strlen(customDnsParam) > 0)
            {
                uint32_t ipasInt = esp_ip4addr_aton(customDnsParam);
                if (ipasInt == UINT32_MAX || ipasInt == 0)
                {
                    ESP_LOGW(TAG, "Invalid custom DNS. Setting back to default!");
                    setDNSToDefault(&nvs);
                }
                else
                {
                    esp_ip4_addr_t *addr = malloc(16);
                    addr->addr = ipasInt;
                    esp_ip4addr_ntoa(addr, customDnsParam, 16);
                    ESP_LOGI(TAG, "DNS set to: %s", customDnsParam);
                    ESP_ERROR_CHECK(nvs_set_str(nvs, "custom_dns", customDnsParam));
                }
            }
            else
            {
                setDNSToDefault(&nvs);
            }
        }
        else
        {
            ESP_LOGI(TAG, "DNS set to: %s", param);
            ESP_ERROR_CHECK(nvs_set_str(nvs, "custom_dns", param));
        }
    }
    else
    {
        setDNSToDefault(&nvs);
    }
    readUrlParameterIntoBuffer(buf, "netmask", param, contentLength);
    if (strlen(param) > 0)
    {
        if (strcmp("classa", param) == 0)
        {
            ESP_LOGI(TAG, "Netmask set to Class A");
            ESP_ERROR_CHECK(nvs_set_str(nvs, "netmask", DEFAULT_NETMASK_CLASS_A));
        }
        else if (strcmp("classb", param) == 0)
        {
            ESP_LOGI(TAG, "Netmask set to Class B");
            ESP_ERROR_CHECK(nvs_set_str(nvs, "netmask", DEFAULT_NETMASK_CLASS_B));
        }
        else if (strcmp("classc", param) == 0)
        {
            ESP_LOGI(TAG, "Netmask set to Class C");
            ESP_ERROR_CHECK(nvs_set_str(nvs, "netmask", DEFAULT_NETMASK_CLASS_C));
        }
        else
        {
            readUrlParameterIntoBuffer(buf, "mask", param, contentLength);
            if (is_valid_subnet_mask(param))
            {
                ESP_LOGI(TAG, "Netmask set to %s", param);
                ESP_ERROR_CHECK(nvs_set_str(nvs, "netmask", param));
            }
            else
            {
                ESP_LOGW(TAG, "Invalid custom subnetmask. Setting to default.");
                ESP_ERROR_CHECK(nvs_set_str(nvs, "netmask", DEFAULT_NETMASK_CLASS_C));
            }
        }
    }
    readUrlParameterIntoBuffer(buf, "hostname", param, contentLength);
    if (strlen(param) > 0)
    {
        ESP_LOGI(TAG, "Set hostname to: %s", param);
        ESP_ERROR_CHECK(nvs_set_str(nvs, "hostname", param));
    }
    else
    {
        ESP_LOGI(TAG, "Erasing hostname. Will be regenerated on boot.");
        nvs_erase_key(nvs, "hostname");
    }

    {
        // OTA source URL. Empty input clears the override → fall back to upstream default.
        // Buffer needs to be large enough for full URL; reuse a sized stack buffer.
        char otaParam[256];
        readUrlParameterIntoBuffer(buf, "ota_url", otaParam, sizeof(otaParam));
        if (strlen(otaParam) > 0)
        {
            ESP_LOGI(TAG, "Set ota_url to: %s", otaParam);
            ESP_ERROR_CHECK(nvs_set_str(nvs, "ota_url", otaParam));
        }
        else
        {
            ESP_LOGI(TAG, "Clearing custom ota_url (using upstream default)");
            nvs_erase_key(nvs, "ota_url");
        }
    }

    readUrlParameterIntoBuffer(buf, "octet", param, contentLength);
    int octet = atoi(param);
    if (strlen(param) > 0 && octet >= 0 && octet <= 255)
    {
        ESP_LOGI(TAG, "Set third octet to: %d", octet);
        ESP_ERROR_CHECK(nvs_set_i32(nvs, "octet", octet));
    }
    else
    {
        ESP_LOGW(TAG, "Invalid octet parameter. Will be erased");
        nvs_erase_key(nvs, "octet");
    }
    readUrlParameterIntoBuffer(buf, "txpower", param, contentLength);
    int txPower = atoi(param);
    if (txPower >= 8 && txPower <= 84)
    {
        ESP_LOGI(TAG, "Setting Wifi tx power to %d.", txPower);
        ESP_ERROR_CHECK(nvs_set_i32(nvs, "txpower", txPower));
    }
    readUrlParameterIntoBuffer(buf, "bandwith", param, contentLength);
    int useLowerBandwith = atoi(param);
    if (useLowerBandwith == 1)
    {
        ESP_LOGI(TAG, "Using lower bandwith with 40 MHz");
        ESP_ERROR_CHECK(nvs_set_i32(nvs, "lower_bandwith", 1));
    }
    else
    {
        nvs_erase_key(nvs, "lower_bandwith");
    }

    nvs_commit(nvs);
    nvs_close(nvs);
}

esp_err_t apply_get_handler(httpd_req_t *req)
{

    if (isLocked())
    {
        return redirectToLock(req);
    }
    extern const char apply_start[] asm("_binary_apply_html_start");
    extern const char apply_end[] asm("_binary_apply_html_end");
    ESP_LOGI(TAG, "Requesting apply page");
    closeHeader(req);

    char *redirectUrl = getRedirectUrl(req);
    if (redirectUrl == NULL)
    {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Unable to determine redirect address");
    }

    size_t pageLength = (size_t)(apply_end - apply_start) + strlen(redirectUrl) - 2 + 1;
    char *apply_page = malloc(pageLength);
    if (apply_page == NULL)
    {
        free(redirectUrl);
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Out of memory");
    }

    ESP_LOGI(TAG, "Redirecting after apply to '%s'", redirectUrl);
    sprintf(apply_page, apply_start, redirectUrl);
    free(redirectUrl);

    esp_err_t result = httpd_resp_send(req, apply_page, HTTPD_RESP_USE_STRLEN);
    free(apply_page);
    return result;
}
esp_err_t apply_post_handler(httpd_req_t *req)
{
    if (isLocked())
    {
        return redirectToLock(req);
    }
    httpd_req_to_sockfd(req);

    const size_t maxContentLength = 4096;
    if ((size_t)req->content_len > maxContentLength)
    {
        ESP_LOGE(TAG, "Request body is too large: %zu bytes", req->content_len);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Request body too large");
    }

    size_t remaining = req->content_len;
    int ret = 0;
    ESP_LOGI(TAG, "Content length  => %zu", req->content_len);
    char buf[100];
    size_t contentOffset = 0;
    char *content = malloc((size_t)req->content_len + 1);
    if (content == NULL)
    {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Out of memory");
    }
    content[0] = '\0';

    while (remaining > 0)
    {
        /* Read the data for the request */
        if ((ret = httpd_req_recv(req, buf, MIN(remaining, sizeof(buf)))) <= 0)
        {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT)
            {
                continue;
            }
            ESP_LOGE(TAG, "Timeout occured %d", ret);
            free(content);
            return ESP_FAIL;
        }
        memcpy(content + contentOffset, buf, (size_t)ret);
        contentOffset += (size_t)ret;
        content[contentOffset] = '\0';
        remaining -= ret;
        ESP_LOGI(TAG, "%zu bytes total received -> %zu left", contentOffset, remaining);
    }
    char funcParam[9];

    ESP_LOGI(TAG, "getting content %s", content);

    readUrlParameterIntoBuffer(content, "func", funcParam, 9);

    ESP_LOGI(TAG, "Function => %s", funcParam);

    if (strcmp(funcParam, "config") == 0)
    {
        applyApStaConfig(content);
    }
    if (strcmp(funcParam, "erase") == 0)
    {
        eraseNvs();
    }
    if (strcmp(funcParam, "advanced") == 0)
    {
        applyAdvancedConfig(content);
    }
    free(content);
    restartByTimerinS(1);

    return apply_get_handler(req);
}