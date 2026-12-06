#include "helper.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static const char *TAG = "urihelper";

char *html_escape(const char *src)
{
    if (src == NULL)
    {
        src = "";
    }
    size_t len = 0;
    for (const char *p = src; *p != '\0'; p++)
    {
        switch (*p)
        {
        case '&':
            len += 5; // &amp;
            break;
        case '<':
        case '>':
            len += 4; // &lt; / &gt;
            break;
        case '"':
            len += 6; // &quot;
            break;
        case '\'':
            len += 5; // &#39;
            break;
        default:
            len += 1;
            break;
        }
    }
    char *out = malloc(len + 1);
    if (out == NULL)
    {
        return NULL;
    }
    char *q = out;
    for (const char *p = src; *p != '\0'; p++)
    {
        switch (*p)
        {
        case '&':
            memcpy(q, "&amp;", 5);
            q += 5;
            break;
        case '<':
            memcpy(q, "&lt;", 4);
            q += 4;
            break;
        case '>':
            memcpy(q, "&gt;", 4);
            q += 4;
            break;
        case '"':
            memcpy(q, "&quot;", 6);
            q += 6;
            break;
        case '\'':
            memcpy(q, "&#39;", 5);
            q += 5;
            break;
        default:
            *q++ = *p;
            break;
        }
    }
    *q = '\0';
    return out;
}

void preprocess_string(char *str)
{
    char *p, *q;

    for (p = q = str; *p != 0; p++)
    {
        if (*(p) == '%' && *(p + 1) != 0 && *(p + 2) != 0)
        {
            // quoted hex
            uint8_t a;
            p++;
            if (*p <= '9')
                a = *p - '0';
            else
                a = toupper((unsigned char)*p) - 'A' + 10;
            a <<= 4;
            p++;
            if (*p <= '9')
                a += *p - '0';
            else
                a += toupper((unsigned char)*p) - 'A' + 10;
            *q++ = a;
        }
        else if (*(p) == '+')
        {
            *q++ = ' ';
        }
        else
        {
            *q++ = *p;
        }
    }
    *q = '\0';
}

void readUrlParameterIntoBuffer(char *parameterString, char *parameter, char *buffer, size_t paramLength)
{
    if (httpd_query_key_value(parameterString, parameter, buffer, paramLength) == ESP_OK)
    {
        preprocess_string(buffer);
        ESP_LOGI(TAG, "Found '%s' parameter => %s", parameter, buffer);
    }
    else
    {
        ESP_LOGI(TAG, "Parameter '%s' not found", parameter);
        buffer[0] = '\0';
    }
}

esp_err_t fill_post_buffer(httpd_req_t *req, char *buf, size_t len)
{
    int ret, remaining = len;

    while (remaining > 0)
    {
        /* Read the data for the request */
        if ((ret = httpd_req_recv(req, buf, MIN(remaining, len))) <= 0)
        {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT)
            {
                continue;
            }
            ESP_LOGE(TAG, "Timeout occurred");
            return ESP_FAIL;
        }

        remaining -= ret;
    }

    return ESP_OK;
}

bool is_valid_subnet_mask(char *subnet_mask)
{
    const char *cursor = subnet_mask;
    unsigned int mask_value = 0;

    for (int i = 0; i < 4; i++)
    {
        char *end;
        if (!isdigit((unsigned char)*cursor))
        {
            ESP_LOGE(TAG, "%s is not a valid subnet mask.", subnet_mask);
            return false;
        }

        long octet = strtol(cursor, &end, 10);
        if (octet > 255 || (i < 3 && *end != '.') || (i == 3 && *end != '\0'))
        {
            ESP_LOGE(TAG, "%s is not a valid subnet mask.", subnet_mask);
            return false;
        }

        mask_value = (mask_value << 8) | (unsigned int)octet;
        cursor = end + (i < 3 ? 1 : 0);
    }

    unsigned int inverted_mask = ~mask_value;
    if ((inverted_mask & (inverted_mask + 1)) != 0)
    {
        ESP_LOGE(TAG, "%s is not a valid subnet mask. The bits after the last 1 have to be zero.", subnet_mask);
        return false;
    }

    return true;
}