#include "handler.h"
#include "vpn_manager.h"

#include <stdlib.h>
#include <string.h>

static const char vpn_page[] =
    "<!DOCTYPE html><html lang=\"en\"><head>"
    "<link href=\"favicon.ico\" rel=\"shortcut icon\" type=\"image/x-icon\">"
    "<meta charset=\"utf-8\"><meta content=\"width=device-width, initial-scale=1\" name=\"viewport\">"
    "<link href=\"styles-67aa3b0203355627b525be2ea57be7bf.css\" rel=\"stylesheet\">"
    "<title>WireGuard VPN</title></head><body><div class=\"container\">"
    "<div class=\"row text-center p-3\"><h1>WireGuard VPN</h1></div>"
    "<div class=\"alert alert-%s text-center\">VPN status: %s</div>"
    "<form action=\"/vpn\" method=\"POST\">"
    "<h2>Connection</h2>"
    "<div class=\"form-check form-switch mt-4\"><input class=\"form-check-input\" type=\"checkbox\" id=\"enabled\" name=\"enabled\" %s>"
    "<label class=\"form-check-label\" for=\"enabled\">Enable VPN</label></div>"
    "<div class=\"form-check form-switch mt-2\"><input class=\"form-check-input\" type=\"checkbox\" id=\"killswitch\" name=\"killswitch\" %s>"
    "<label class=\"form-check-label\" for=\"killswitch\">Kill switch</label></div>"
    "<div class=\"form-check form-switch mt-2\"><input class=\"form-check-input\" type=\"checkbox\" id=\"route_all\" name=\"route_all\" %s>"
    "<label class=\"form-check-label\" for=\"route_all\">Route all traffic through VPN</label></div>"
    "<h2 class=\"mt-4\">WireGuard peer</h2>"
    "<div class=\"form-group row mt-2\"><label class=\"col-4\" for=\"vpn_private_key\">Private key</label>"
    "<div class=\"col-8\"><input class=\"form-control\" id=\"vpn_private_key\" name=\"vpn_private_key\" maxlength=\"64\" type=\"password\" value=\"%s\"></div></div>"
    "<div class=\"form-group row mt-2\"><label class=\"col-4\" for=\"vpn_public_key\">Peer public key</label>"
    "<div class=\"col-8\"><input class=\"form-control\" id=\"vpn_public_key\" name=\"vpn_public_key\" maxlength=\"64\" value=\"%s\"></div></div>"
    "<div class=\"form-group row mt-2\"><label class=\"col-4\" for=\"vpn_preshared_key\">Preshared key</label>"
    "<div class=\"col-8\"><input class=\"form-control\" id=\"vpn_preshared_key\" name=\"vpn_preshared_key\" maxlength=\"64\" type=\"password\"></div></div>"
    "<div class=\"form-group row mt-2\"><label class=\"col-4\" for=\"vpn_endpoint\">Endpoint</label>"
    "<div class=\"col-8\"><input class=\"form-control\" id=\"vpn_endpoint\" name=\"vpn_endpoint\" placeholder=\"vpn.example.com\" value=\"%s\"></div></div>"
    "<div class=\"form-group row mt-2\"><label class=\"col-4\" for=\"vpn_port\">Port</label>"
    "<div class=\"col-8\"><input class=\"form-control\" id=\"vpn_port\" name=\"vpn_port\" type=\"number\" min=\"1\" max=\"65535\" value=\"51820\"></div></div>"
    "<div class=\"form-group row mt-2\"><label class=\"col-4\" for=\"vpn_keepalive\">Persistent keepalive</label>"
    "<div class=\"col-8\"><input class=\"form-control\" id=\"vpn_keepalive\" name=\"vpn_keepalive\" type=\"number\" min=\"0\" max=\"65535\" value=\"0\"></div></div>"
    "<h2 class=\"mt-4\">Tunnel network</h2>"
    "<div class=\"form-group row mt-2\"><label class=\"col-4\" for=\"vpn_address\">Tunnel address</label>"
    "<div class=\"col-8\"><input class=\"form-control\" id=\"vpn_address\" name=\"vpn_address\" placeholder=\"10.0.0.2\" value=\"%s\"></div></div>"
    "<div class=\"form-group row mt-2\"><label class=\"col-4\" for=\"vpn_netmask\">Netmask</label>"
    "<div class=\"col-8\"><input class=\"form-control\" id=\"vpn_netmask\" name=\"vpn_netmask\" value=\"255.255.255.0\"></div></div>"
    "<div class=\"form-group row mt-2\"><label class=\"col-4\" for=\"vpn_dns\">DNS server</label>"
    "<div class=\"col-8\"><input class=\"form-control\" id=\"vpn_dns\" name=\"vpn_dns\" placeholder=\"10.0.0.1\"></div></div>"
    "<div class=\"form-group row mt-2\"><label class=\"col-4\" for=\"vpn_mtu\">MTU (1280-1420)</label>"
    "<div class=\"col-8\"><input class=\"form-control\" id=\"vpn_mtu\" name=\"vpn_mtu\" type=\"number\" min=\"1280\" max=\"1420\" value=\"1420\"></div></div>"
    "<div class=\"form-group row col-6 offset-3 mt-4\"><input class=\"btn btn-primary\" type=\"submit\" value=\"Save configuration\"></div>"
    "</form><h2 class=\"mt-4\">Import configuration</h2>"
    "<p class=\"text-muted\">Paste a standard WireGuard .conf file to import the client settings.</p>"
    "<form action=\"/vpn/import\" method=\"POST\"><textarea class=\"form-control\" name=\"config\" rows=\"10\" placeholder=\"[Interface]\nPrivateKey = ...\nAddress = 10.0.0.2/32\n\n[Peer]\nPublicKey = ...\nEndpoint = vpn.example.com:51820\nAllowedIPs = 0.0.0.0/0\"></textarea>"
    "<div class=\"form-group row col-6 offset-3 mt-3\"><input class=\"btn btn-secondary\" type=\"submit\" value=\"Import configuration\"></div></form>"
    "<div class=\"form-group row col-6 offset-3 mt-4\"><a href=\"/\" class=\"btn btn-light\">Back</a></div>"
    "</div></body></html>";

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
