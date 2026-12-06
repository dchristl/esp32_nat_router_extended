#include "handler.h"
#include "vpn_manager.h"

#include <stdlib.h>
#include <string.h>

static void send_page(httpd_req_t *req)
{
    extern const char vpn_page[];

    char *private_key = NULL;
    char *public_key = NULL;
    char *endpoint = NULL;
    char *address = NULL;
    get_config_param_str("vpn_private_key", &private_key);
    get_config_param_str("vpn_public_key", &public_key);
    get_config_param_str("vpn_endpoint", &endpoint);
    get_config_param_str("vpn_address", &address);

    size_t size = strlen(vpn_page) + 2048;
    char *page = malloc(size);
    if (page == NULL)
        return;
    snprintf(page, size, vpn_page,
             vpn_is_connected() ? "success" : "secondary",
             vpn_is_connected() ? "connected" : "disconnected",
             vpn_enabled ? "checked" : "",
             vpn_killswitch ? "checked" : "",
             vpn_route_all ? "checked" : "",
             private_key != NULL ? private_key : "",
             public_key != NULL ? public_key : "",
             endpoint != NULL ? endpoint : "",
             address != NULL ? address : "");
    free(private_key);
    free(public_key);
    free(endpoint);
    free(address);

    closeHeader(req);
    httpd_resp_send(req, page, HTTPD_RESP_USE_STRLEN);
    free(page);
}

esp_err_t vpn_get_handler(httpd_req_t *req)
{
    if (isLocked())
        return redirectToLock(req);
    send_page(req);
    return ESP_OK;
}

esp_err_t vpn_post_handler(httpd_req_t *req)
{
    if (isLocked())
        return redirectToLock(req);

    if (req->content_len <= 0 || req->content_len > 4096)
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid VPN form");

    char *body = malloc((size_t)req->content_len + 1);
    if (body == NULL)
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Out of memory");
    if (fill_post_buffer(req, body, req->content_len) != ESP_OK)
    {
        free(body);
        return ESP_FAIL;
    }
    body[req->content_len] = '\0';
    esp_err_t err = vpn_apply_form(body);
    free(body);
    if (err != ESP_OK)
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid VPN configuration");
    return httpd_resp_set_hdr(req, "Location", "/vpn") == ESP_OK
               ? httpd_resp_send(req, NULL, 0)
               : err;
}

esp_err_t vpn_import_post_handler(httpd_req_t *req)
{
    if (isLocked())
        return redirectToLock(req);
    if (req->content_len <= 0 || req->content_len > 4096)
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid WireGuard configuration");

    char *body = malloc((size_t)req->content_len + 1);
    if (body == NULL)
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Out of memory");
    if (fill_post_buffer(req, body, req->content_len) != ESP_OK)
    {
        free(body);
        return ESP_FAIL;
    }
    body[req->content_len] = '\0';
    char *config = malloc((size_t)req->content_len + 1);
    if (config == NULL)
    {
        free(body);
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Out of memory");
    }
    readUrlParameterIntoBuffer(body, "config", config, (size_t)req->content_len + 1);
    esp_err_t err = vpn_import_config(config);
    free(config);
    free(body);
    if (err != ESP_OK)
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid WireGuard configuration");
    return httpd_resp_set_hdr(req, "Location", "/vpn") == ESP_OK
               ? httpd_resp_send(req, NULL, 0)
               : err;
}
