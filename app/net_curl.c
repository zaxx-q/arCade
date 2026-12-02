/* libcurl behind the LbnTransport interface. One request at a time; net_poll is called once per frame and
 * never waits: libcurl's multi interface does the connecting, the TLS handshake and the transfer in small
 * steps (the name lookup runs in a thread of libcurl, where the library was built that way). */
#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arcade/assets.h"
#include "arcade/str.h"
#include "arcade/version.h"
#include "net.h"

#define NET_CONNECT_MS 4000L /* give up on connecting (name lookup + TCP + TLS) after this long ... */
#define NET_TOTAL_MS 8000L   /* ... and on the whole request after this long */

static CURLM *g_multi;
static CURL *g_easy; /* the request in flight; NULL when idle */
static struct curl_slist *g_headers;
static char g_base[256];
static bool g_tls;                /* the server address is https (else: http on this computer) */
static char g_post[LBN_BODY_MAX]; /* libcurl keeps a pointer to the POST body until the request ends */
static char g_answer[LBN_BODY_MAX];
static size_t g_answer_len;

#ifdef ARCADE_CURL_NEEDS_CA_BUNDLE
/* A libcurl built into the program (static, with OpenSSL: cmake/ArcadeCurl.cmake) has no certificate store of
 * its own, and the path of the build computer would be wrong on most others. So the file of trusted
 * certificates is looked for here, once, when the program starts: $SSL_CERT_FILE (the OpenSSL convention)
 * first, then the places where the common distributions keep it. If there is none, https requests fail like
 * an unreachable server does ("offline"). They are never sent without checking the server's certificate. */
static const char *const CA_BUNDLE_PATHS[] = {
    "/etc/ssl/certs/ca-certificates.crt",                /* Debian, Ubuntu, Arch, Gentoo */
    "/etc/pki/tls/certs/ca-bundle.crt",                  /* Fedora, RHEL and relatives */
    "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem", /* the file the one above points to */
    "/etc/ssl/ca-bundle.pem",                            /* openSUSE */
    "/etc/ssl/cert.pem",                                 /* Alpine, macOS, OpenBSD */
    "/usr/local/share/certs/ca-root-nss.crt",            /* FreeBSD */
};
static char g_ca_file[512]; /* the one found; "" = none */

/* A file that exists and has something in it (a directory opens too, but nothing can be read from it). */
static bool is_usable_file(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
        return false;
    int first = fgetc(fp);
    fclose(fp);
    return first != EOF;
}

static void find_ca_bundle(void) {
    g_ca_file[0] = '\0';
    const char *env = getenv("SSL_CERT_FILE");
    if (env != NULL && strlen(env) < sizeof(g_ca_file) && is_usable_file(env)) {
        arc_strlcpy(g_ca_file, env, sizeof(g_ca_file));
        return;
    }
    for (size_t i = 0; i < sizeof(CA_BUNDLE_PATHS) / sizeof(CA_BUNDLE_PATHS[0]); i++)
        if (is_usable_file(CA_BUNDLE_PATHS[i])) {
            arc_strlcpy(g_ca_file, CA_BUNDLE_PATHS[i], sizeof(g_ca_file));
            return;
        }
    fprintf(stderr, "online: no file of trusted certificates found (set SSL_CERT_FILE to one), so the "
                    "online leaderboard cannot connect\n");
}
#endif

#ifdef ARCADE_CURL_EMBEDDED_CA
/* The other way (Android, with mbedTLS built into the program): a phone keeps its trusted certificates where
 * an app may not read them, so the list of Mozilla's root certificates travels inside the program
 * (assets/certs/cacert.pem, tools/update_ca_bundle.sh) and is handed to libcurl from memory, as a blob. A
 * file named by $SSL_CERT_FILE replaces it (the OpenSSL convention; it is how the local-server test supplies
 * its own certificate). If there is none, https requests fail like an unreachable server does ("offline"):
 * they are never sent without checking the server's certificate. */
static ArcAsset g_ca; /* alive from net_open to net_close: libcurl reads it without copying */

static void load_ca_bundle(void) {
    const char *env = getenv("SSL_CERT_FILE");
    if (env != NULL && env[0] != '\0')
        g_ca = arc_asset_read_file(env);
    if (g_ca.data == NULL)
        g_ca = arc_asset_load(NULL, "certs/cacert.pem");
    if (g_ca.data == NULL || g_ca.size == 0)
        fprintf(stderr, "online: no file of trusted certificates found, so the online leaderboard cannot "
                        "connect\n");
}
#endif

/* libcurl hands the answer over in pieces. An answer bigger than ours is not an answer of this server:
 * returning 0 aborts the transfer, which comes out as "no answer" (status 0). */
static size_t on_data(char *chunk, size_t size, size_t count, void *unused) {
    (void)unused;
    size_t n = size * count;
    if (g_answer_len + n >= sizeof(g_answer))
        return 0;
    memcpy(g_answer + g_answer_len, chunk, n);
    g_answer_len += n;
    g_answer[g_answer_len] = '\0';
    return n;
}

bool net_open(const char *base_url) {
    if (g_multi != NULL)
        return true;
    if (!lbn_valid_base_url(base_url)) {
        fprintf(stderr,
                "online: refusing the server address \"%s\" (it must be https://host, or http://localhost)\n",
                base_url);
        return false;
    }
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        fprintf(stderr, "online: libcurl could not start\n");
        return false;
    }
    g_multi = curl_multi_init();
    if (g_multi == NULL) {
        curl_global_cleanup();
        return false;
    }
    arc_strlcpy(g_base, base_url, sizeof(g_base));
    g_tls = strncmp(base_url, "https://", 8) == 0;
#ifdef ARCADE_CURL_NEEDS_CA_BUNDLE
    if (g_tls)
        find_ca_bundle();
#endif
#ifdef ARCADE_CURL_EMBEDDED_CA
    if (g_tls)
        load_ca_bundle();
#endif
    return true;
}

/* Ends the request in flight, if any, and frees what it used. */
static void release(void) {
    if (g_easy != NULL) {
        curl_multi_remove_handle(g_multi, g_easy);
        curl_easy_cleanup(g_easy);
        g_easy = NULL;
    }
    curl_slist_free_all(g_headers);
    g_headers = NULL;
}

void net_close(void) {
    if (g_multi == NULL)
        return;
    release();
    curl_multi_cleanup(g_multi);
    g_multi = NULL;
    curl_global_cleanup();
#ifdef ARCADE_CURL_EMBEDDED_CA
    arc_asset_release(&g_ca); /* after the last request: libcurl no longer reads it */
#endif
}

/* Only the protocol of the address is allowed, whatever the server answers. */
static void limit_protocols(CURL *h) {
#if LIBCURL_VERSION_NUM >= 0x075500 /* 7.85.0 */
    curl_easy_setopt(h, CURLOPT_PROTOCOLS_STR, g_tls ? "https" : "http");
#else
    curl_easy_setopt(h, CURLOPT_PROTOCOLS, g_tls ? (long)CURLPROTO_HTTPS : (long)CURLPROTO_HTTP);
#endif
}

static bool net_start(void *ctx, const char *method, const char *path, const char *token, const char *body) {
    (void)ctx;
    if (g_multi == NULL || g_easy != NULL)
        return false;
    char url[sizeof(g_base) + LBN_PATH_MAX];
    int n = snprintf(url, sizeof(url), "%s%s", g_base, path);
    if (n < 0 || (size_t)n >= sizeof(url))
        return false;
    g_easy = curl_easy_init();
    if (g_easy == NULL)
        return false;
    g_answer_len = 0;
    g_answer[0] = '\0';

    g_headers = curl_slist_append(NULL, "Content-Type: text/plain; charset=utf-8");
    if (g_headers != NULL)
        g_headers = curl_slist_append(g_headers, "Expect:"); /* no "100 Continue" round trip */
    if (g_headers != NULL &&
        token != NULL) { /* a token is only A-Z a-z 0-9 - _ (lbn_valid_token): no header trick */
        char line[LBN_TOKEN_MAX + 32];
        snprintf(line, sizeof(line), "Authorization: Bearer %s", token);
        g_headers = curl_slist_append(g_headers, line);
    }
    if (g_headers == NULL) {
        release();
        return false;
    }

    curl_easy_setopt(g_easy, CURLOPT_URL, url);
    limit_protocols(g_easy);
#ifdef ARCADE_CURL_NEEDS_CA_BUNDLE
    if (g_tls && g_ca_file[0] != '\0')
        curl_easy_setopt(g_easy, CURLOPT_CAINFO, g_ca_file);
#endif
#ifdef ARCADE_CURL_EMBEDDED_CA
    if (g_tls && g_ca.data != NULL && g_ca.size > 0) {
        struct curl_blob blob;
        blob.data =
            (void *)g_ca.data; /* libcurl does not write to it (CURL_BLOB_NOCOPY: it is read in place) */
        blob.len = g_ca.size;
        blob.flags = CURL_BLOB_NOCOPY;
        curl_easy_setopt(g_easy, CURLOPT_CAINFO_BLOB, &blob);
    }
#endif
#ifdef CURLSSLOPT_REVOKE_BEST_EFFORT
    /* Schannel (Windows) refuses a connection when it cannot reach the server that says whether the
     * certificate was revoked (some company networks and hotspots block it). Go on in that case: the
     * certificate itself is still checked. Other TLS libraries ignore this. */
    curl_easy_setopt(g_easy, CURLOPT_SSL_OPTIONS, (long)CURLSSLOPT_REVOKE_BEST_EFFORT);
#endif
    curl_easy_setopt(g_easy, CURLOPT_FOLLOWLOCATION,
                     0L); /* a redirect is a hotspot's login page: not our answer */
    curl_easy_setopt(g_easy, CURLOPT_HTTPHEADER, g_headers);
    curl_easy_setopt(g_easy, CURLOPT_USERAGENT, "arCade/" ARCADE_VERSION_STRING);
    curl_easy_setopt(g_easy, CURLOPT_CONNECTTIMEOUT_MS, NET_CONNECT_MS);
    curl_easy_setopt(g_easy, CURLOPT_TIMEOUT_MS, NET_TOTAL_MS);
    curl_easy_setopt(g_easy, CURLOPT_NOSIGNAL, 1L); /* no signals: the timeouts work in any thread setup */
    curl_easy_setopt(g_easy, CURLOPT_WRITEFUNCTION, on_data);
    if (strcmp(method, "POST") == 0) {
        arc_strlcpy(g_post, body, sizeof(g_post));
        curl_easy_setopt(g_easy, CURLOPT_POST, 1L);
        curl_easy_setopt(g_easy, CURLOPT_POSTFIELDS, g_post);
        curl_easy_setopt(g_easy, CURLOPT_POSTFIELDSIZE, (long)strlen(g_post));
    } else {
        curl_easy_setopt(g_easy, CURLOPT_HTTPGET, 1L);
    }
    if (curl_multi_add_handle(g_multi, g_easy) != CURLM_OK) {
        release();
        return false;
    }
    return true;
}

static bool net_poll(void *ctx, LbnReply *reply) {
    (void)ctx;
    reply->status = 0;
    reply->body[0] = '\0';
    if (g_easy == NULL) /* nothing is running: report "no answer" rather than wait for ever */
        return true;
    int running = 0;
    if (curl_multi_perform(g_multi, &running) == CURLM_OK && running > 0)
        return false; /* still on its way */

    CURLcode result = CURLE_FAILED_INIT;
    int queued = 0;
    for (CURLMsg *m = curl_multi_info_read(g_multi, &queued); m != NULL;
         m = curl_multi_info_read(g_multi, &queued))
        if (m->msg == CURLMSG_DONE && m->easy_handle == g_easy)
            result = m->data.result;
    if (result == CURLE_OK) { /* no answer at all (connection, TLS or timeout error) stays at status 0 */
        long code = 0;
        curl_easy_getinfo(g_easy, CURLINFO_RESPONSE_CODE, &code);
        reply->status = (int)code;
        arc_strlcpy(reply->body, g_answer, sizeof(reply->body));
    }
    release();
    return true;
}

LbnTransport net_transport(void) {
    LbnTransport t = {net_start, net_poll, NULL};
    return t;
}
