#include "handler.h"
#include "vpn_manager.h"

#include <stdlib.h>
#include <string.h>

static const char vpn_page[] =
    "<!doctype html><html><head><meta charset=\"utf-8\">"
    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
    "<title>WireGuard VPN</title></head><body>"
    "<h1>WireGuard VPN</h1><form action=\"/vpn\" method=\"post\">"
    "<label><input type=\"checkbox\" name=\"enabled\" %s> Enable VPN</label><br>"
    "<label><input type=\"checkbox\" name=\"killswitch\" %s> Kill switch</label><br>"
    "<label><input type=\"checkbox\" name=\"route_all\" %s> Route all traffic through VPN</label><br>"
    "Private key:<br><input name=\"vpn_private_key\" size=\"64\" value=\"%s\"><br>"
    "Peer public key:<br><input name=\"vpn_public_key\" size=\"64\" value=\"%s\"><br>"
    "Endpoint (host or IP):<br><input name=\"vpn_endpoint\" size=\"64\" value=\"%s\"><br>"
    "Tunnel address:<br><input name=\"vpn_address\" value=\"%s\"><br>"
    "Netmask:<br><input name=\"vpn_netmask\" value=\"255.255.255.0\"><br>"
    "Preshared key:<br><input name=\"vpn_preshared_key\" size=\"64\"><br>"
    "DNS:<br><input name=\"vpn_dns\"><br>"
    "Port:<br><input name=\"vpn_port\" value=\"51820\"><br>"
    "Persistent keepalive:<br><input name=\"vpn_keepalive\" value=\"0\"><br>"
    "MTU (1280-1420):<br><input name=\"vpn_mtu\" value=\"1420\"><br>"
    "<button type=\"submit\">Save configuration (reboot required)</button></form>"
    "<h2>Import WireGuard configuration</h2>"
    "<form action=\"/vpn/import\" method=\"post\">"
    "<textarea name=\"config\" rows=\"12\" cols=\"60\"></textarea><br>"
    "<button type=\"submit\">Import configuration</button></form>"
    "<p>VPN status: %s</p><a href=\"/\">Back</a></body></html>";

static void send_page(httpd_req_t *req)
{
    char *private_key = NULL;
    char *public_key = NULL;
    char *endpoint = NULL;
    char *address = NULL;
    get_config_param_str("vpn_private_key", &private_key);
    get_config_param_str("vpn_public_key", &public_key);
    get_config_param_str("vpn_endpoint", &endpoint);
    get_config_param_str("vpn_address", &address);

    size_t size = sizeof(vpn_page) + 2048;
    char *page = malloc(size);
    if (page == NULL)
        return;
    snprintf(page, size, vpn_page,
             vpn_enabled ? "checked" : "",
             vpn_killswitch ? "checked" : "",
             vpn_route_all ? "checked" : "",
             private_key != NULL ? private_key : "",
             public_key != NULL ? public_key : "",
             endpoint != NULL ? endpoint : "",
             address != NULL ? address : "",
             vpn_is_connected() ? "connected" : "disconnected");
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
