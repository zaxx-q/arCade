#!/usr/bin/env bash
# The TLS stack of the Android build (libcurl + mbedTLS + the certificates compiled into the program), tried on this
# computer against a throw-away HTTPS server on localhost, with certificates made on the spot:
#   1. the server's certificate is signed by a CA we give the program (SSL_CERT_FILE): the request goes through;
#   2. the same server, no such CA (only the Mozilla list inside the program): refused, nothing reaches the server;
#   3. a name the certificate was not made for (127.0.0.2): refused, nothing reaches the server.
# 2 and 3 matter as much as 1: they show the program really checks who it talks to.
# What it does not show: the real server (arcade-leaderboard...workers.dev) or a phone's network.
#
#   bash tools/tests/test_online_tls.sh [path/to/arcade_online_probe]
#   (without an argument it configures and builds build/online_tls: libcurl + mbedTLS from source, a minute or two)
#   needs: cmake, a C compiler, openssl, python3, and a network on the first build (the sources of libcurl and mbedTLS)
set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
probe="${1:-}"
if [ -z "$probe" ]; then
  build=build/online_tls
  gen=""
  if [ ! -f "$build/CMakeCache.txt" ] && command -v ninja >/dev/null 2>&1; then
    gen="-G Ninja"
  fi
  # shellcheck disable=SC2086
  cmake -S . -B "$build" $gen -DCMAKE_BUILD_TYPE=Release -DARCADE_ONLINE=ON -DARCADE_ONLINE_BUNDLE_CURL=ON \
    -DARCADE_CURL_TLS=MBEDTLS -DARCADE_HEADLESS=ON >/dev/null || { echo "FAIL: cmake configure"; exit 1; }
  cmake --build "$build" --target arcade_online_probe --parallel >/dev/null || { echo "FAIL: build"; exit 1; }
  probe="$build/bin/arcade_online_probe"
fi
[ -x "$probe" ] || { echo "FAIL: $probe is not there"; exit 1; }

failed=0
passed=0
ok() { echo "ok   $1"; passed=$((passed + 1)); }
bad() { echo "FAIL $1"; failed=$((failed + 1)); }

tmp="$(mktemp -d)"
server_pid=""
cleanup() { [ -n "$server_pid" ] && kill "$server_pid" 2>/dev/null; rm -rf "$tmp"; }
trap cleanup EXIT

# a CA and a server certificate for localhost / 127.0.0.1 (short lived, P-256: quick to make)
openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout "$tmp/ca.key" -out "$tmp/ca.pem" \
  -days 2 -subj "/CN=arCade test CA" -addext "basicConstraints=critical,CA:TRUE" \
  -addext "keyUsage=critical,keyCertSign" >/dev/null 2>&1 || { echo "FAIL: openssl could not make the test CA"; exit 1; }
openssl req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout "$tmp/srv.key" -out "$tmp/srv.csr" \
  -subj "/CN=localhost" >/dev/null 2>&1
printf 'subjectAltName=DNS:localhost,IP:127.0.0.1\nbasicConstraints=CA:FALSE\nkeyUsage=digitalSignature\nextendedKeyUsage=serverAuth\n' >"$tmp/ext"
openssl x509 -req -in "$tmp/srv.csr" -CA "$tmp/ca.pem" -CAkey "$tmp/ca.key" -CAcreateserial -out "$tmp/srv.pem" \
  -days 2 -extfile "$tmp/ext" >/dev/null 2>&1 || { echo "FAIL: openssl could not sign the server certificate"; exit 1; }

# the server: answers every request like the real one answers a registration; logs each request it gets
cat >"$tmp/server.py" <<'PY'
import http.server, ssl, sys
d = sys.argv[1]
class H(http.server.BaseHTTPRequestHandler):
    def _answer(self):
        n = int(self.headers.get("Content-Length") or 0)
        if n:
            self.rfile.read(n)
        with open(d + "/requests.log", "a") as f:
            f.write(self.command + " " + self.path + "\n")
        body = b"ok|0123456789abcdefghijklmnopqrstuvwxyzABCD\n"
        self.send_response(200)
        self.send_header("Content-Type", "text/plain")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)
    do_GET = do_POST = _answer
    def log_message(self, *a):
        pass
ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
ctx.load_cert_chain(d + "/srv.pem", d + "/srv.key")
srv = http.server.ThreadingHTTPServer(("0.0.0.0", 0), H)
srv.socket = ctx.wrap_socket(srv.socket, server_side=True)
open(d + "/port", "w").write(str(srv.server_address[1]))
srv.serve_forever()
PY
: >"$tmp/requests.log"
python3 "$tmp/server.py" "$tmp" &
server_pid=$!
for _ in $(seq 1 50); do [ -s "$tmp/port" ] && break; sleep 0.1; done
[ -s "$tmp/port" ] || { echo "FAIL: the test server did not start"; exit 1; }
port="$(cat "$tmp/port")"

# a proxy of this computer must not stand between the program and the test server
unset https_proxy HTTPS_PROXY http_proxy HTTP_PROXY all_proxy ALL_PROXY
export NO_PROXY='*'

run_probe() { # <host> [extra env as VAR=value ...] -> the probe's report
  local host="$1"
  shift
  env ARCADE_PROBE_SECONDS=6 "$@" "$probe" "https://$host:$port" test_table tester 1 2>&1
}
requests() { wc -l <"$tmp/requests.log" | tr -d ' '; }

out="$(run_probe localhost SSL_CERT_FILE="$tmp/ca.pem")"
if printf '%s\n' "$out" | grep -q '^ok   registered'; then ok "a certificate signed by the CA we gave the program is accepted"; else bad "the request through a trusted certificate failed: $out"; fi
if [ "$(requests)" -ge 1 ]; then ok "the server received the request"; else bad "the server received nothing"; fi

before="$(requests)"
out="$(run_probe localhost)" # only the Mozilla list that is compiled into the program: it does not know our CA
if printf '%s\n' "$out" | grep -q '^FAIL registered'; then ok "a certificate of an unknown CA is refused"; else bad "a certificate of an unknown CA was NOT refused: $out"; fi
if [ "$(requests)" = "$before" ]; then ok "and nothing was sent to that server"; else bad "a request reached a server whose certificate is not trusted"; fi

before="$(requests)"
out="$(run_probe 127.0.0.2 SSL_CERT_FILE="$tmp/ca.pem")" # right CA, wrong name
if printf '%s\n' "$out" | grep -q '^FAIL registered'; then ok "a certificate made for another name is refused"; else bad "a certificate made for another name was NOT refused: $out"; fi
if [ "$(requests)" = "$before" ]; then ok "and nothing was sent to that server"; else bad "a request reached a server whose certificate is for another name"; fi

echo "online TLS tests: $passed passed, $failed failed"
[ "$failed" -eq 0 ]
