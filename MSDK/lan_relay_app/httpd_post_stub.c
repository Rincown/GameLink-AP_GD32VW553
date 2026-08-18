/*!
    \file    httpd_post_stub.c
    \brief   Minimal POST handler stubs for lwIP httpd
             Required because LWIP_HTTPD_SUPPORT_POST=1 is set in shared app_cfg.h,
             but this app has no provisioning POST endpoints.
*/

#include "lwip/err.h"

/* forward declaration to avoid including lwip/pbuf.h (conflicts with lwip_import.h) */
struct pbuf;

#if LWIP_HTTPD_SUPPORT_POST

err_t
httpd_post_begin(void *connection, const char *uri, const char *http_request,
                 u16_t http_request_len, int content_len, char *response_uri,
                 u16_t response_uri_len, u8_t *post_auto_wnd)
{
    (void)connection; (void)uri; (void)http_request;
    (void)http_request_len; (void)content_len;
    (void)response_uri; (void)response_uri_len; (void)post_auto_wnd;
    return ERR_VAL;  /* reject all POST requests */
}

err_t
httpd_post_receive_data(void *connection, struct pbuf *p)
{
    (void)connection; (void)p;
    return ERR_VAL;
}

void
httpd_post_finished(void *connection, char *response_uri, u16_t response_uri_len)
{
    (void)connection;
    if (response_uri && response_uri_len > 0)
        response_uri[0] = '\0';
}

#endif /* LWIP_HTTPD_SUPPORT_POST */
