#include "handler.h"

#include <esp_wifi.h>

#include "nvs.h"
#include "cmd_nvs.h"
#include "helper.h"
#include "router_globals.h"

static const char *TAG = "ResultHandler";

const char *ROW_TEMPLATE = "<tr><td class='text-%s'>%s</td><td class='text-%s'>%s</td><td><form action='/' method='POST'><input type='hidden' name='ssid' value='%s'><input type='submit' value='Use' name='use' class='btn btn-primary'/></form></td></tr>";

char *findTextColorForSSID(int8_t rssi)
{
    char *color;
    if (rssi >= -50)
    {
        color = "success";
    }
    else if (rssi >= -70)
    {
        color = "info";
    }
    else
    {
        color = "warning";
    }
    return color;
}

esp_err_t result_download_get_handler(httpd_req_t *req)
{
    if (isLocked())
    {
        return redirectToLock(req);
    }

    httpd_req_to_sockfd(req);

    extern const char result_start[] asm("_binary_result_html_start");
    extern const char result_end[] asm("_binary_result_html_end");
    const size_t result_html_size = (result_end - result_start);

    char *result_param = NULL;
    int allocatedSize = (strlen(ROW_TEMPLATE) + 100) * DEFAULT_SCAN_LIST_SIZE;

    char result[allocatedSize];
    strcpy(result, "");
    get_config_param_str("scan_result", &result_param);
    if (result_param == NULL)
    {
        strcat(result, "<tr><td colspan='3' class='text-danger'>No networks found</td></tr>");
    }
    else
    {
        char *row = result_param;
        while (row != NULL)
        {
            char *next_row = strchr(row, '\x05');
            if (next_row != NULL)
            {
                *next_row = '\0';
                next_row++;
            }

            char *separator = strchr(row, '\x03');
            if (separator == NULL)
            {
                ESP_LOGW(TAG, "Ignoring malformed scan result entry");
            }
            else
            {
                *separator = '\0';
                char *rssi = separator + 1;
                char *end_rssi;
                long rssi_value = strtol(rssi, &end_rssi, 10);

                if (*rssi == '\0' || *end_rssi != '\0' || rssi_value < INT8_MIN || rssi_value > INT8_MAX)
                {
                    ESP_LOGW(TAG, "Ignoring malformed scan result entry");
                }
                else
                {
                    char *escaped_ssid = html_escape(row);
                    if (escaped_ssid == NULL)
                    {
                        ESP_LOGE(TAG, "Could not allocate escaped scan result entry");
                        free(result_param);
                        return ESP_ERR_NO_MEM;
                    }

                    char *css = findTextColorForSSID((int8_t)rssi_value);
                    size_t result_length = strlen(result);
                    int written = snprintf(result + result_length, allocatedSize - result_length,
                                           ROW_TEMPLATE, css, escaped_ssid, css, rssi, escaped_ssid);
                    free(escaped_ssid);

                    if (written < 0 || (size_t)written >= allocatedSize - result_length)
                    {
                        ESP_LOGW(TAG, "Scan result page buffer full");
                        break;
                    }
                }
            }

            row = next_row;
        }
    }
    free(result_param);

    int size = result_html_size + strlen(result);
    char *result_page = malloc(size + 1);
    sprintf(result_page, result_start, result);

    closeHeader(req);

    esp_err_t ret = httpd_resp_send(req, result_page, HTTPD_RESP_USE_STRLEN);
    ESP_LOGI(TAG, "Requesting result page with  %d additional bytes", strlen(result_page));

    free(result_page);
    nvs_handle_t nvs;
    nvs_open(PARAM_NAMESPACE, NVS_READWRITE, &nvs);
    int32_t result_shown = 0;
    get_config_param_int("result_shown", &result_shown);
    nvs_set_i32(nvs, "result_shown", ++result_shown);
    ESP_LOGI(TAG, "Result shown %ld times", result_shown);

    nvs_commit(nvs);
    nvs_close(nvs);
    return ret;
}