#include "vpn_manager.h"

#include "esp_log.h"
#include "esp_netif.h"
#include "lwip/netif.h"
#include "lwip/pbuf.h"
#include "lwip/prot/ip4.h"
#include "router_globals.h"

static const char *TAG = "VPN-Hook";
static netif_input_fn original_input;
static struct netif *ap_netif;

static err_t vpn_ap_input(struct pbuf *packet, struct netif *netif)
{
    if (vpn_enabled && vpn_killswitch && !vpn_is_connected() &&
        packet != NULL && packet->len >= sizeof(struct ip_hdr))
    {
        const struct ip_hdr *header = (const struct ip_hdr *)packet->payload;
        if (IPH_V(header) == 4)
        {
            uint32_t destination = header->dest.addr;
            uint32_t local_subnet = my_ap_ip & PP_HTONL(0xffffff00);
            bool local = (destination & PP_HTONL(0xffffff00)) == local_subnet;
            if (!local && vpn_route_all)
            {
                pbuf_free(packet);
                return ERR_OK;
            }
        }
    }

    return original_input != NULL ? original_input(packet, netif) : ERR_VAL;
}

void vpn_init_ap_hook(void)
{
    if (ap_netif != NULL)
        return;

    esp_netif_t *handle = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
    if (handle == NULL)
        return;

    extern struct netif *esp_netif_get_netif_impl(esp_netif_t *esp_netif);
    ap_netif = esp_netif_get_netif_impl(handle);
    if (ap_netif != NULL)
    {
        original_input = ap_netif->input;
        ap_netif->input = vpn_ap_input;
        ESP_LOGI(TAG, "VPN kill-switch hook initialized");
    }
}
