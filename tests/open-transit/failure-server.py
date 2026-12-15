"""Local HTTP failure simulator for Open Transit tests."""

import json
import time

from http.server import (
    BaseHTTPRequestHandler,
    ThreadingHTTPServer,
)


class Handler(BaseHTTPRequestHandler):

    def log_message(self, format, *args):
        pass

    def respond(self, status, body, content_type="application/json"):
        try:
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            pass

    def do_POST(self):
        length = int(self.headers.get("Content-Length", "0"))
        self.rfile.read(length)

        port = self.server.server_port

        if port == 8781:
            self.respond(503, b'{"error":"Unavailable"}')

        elif port == 8782:
            self.respond(200, b'{invalid json')

        elif port == 8783:
            self.respond(200, b"x" * (2 * 1024 * 1024 + 1))

        elif port == 8784:
            self.send_response(307)
            self.send_header(
                "Location",
                "http://127.0.0.1:8788/v1/rail/enrich"
            )
            self.send_header("Content-Length", "0")
            self.end_headers()

        elif port == 8785:
            time.sleep(15)
            self.respond(200, b'{}')

        elif port == 8786:
            self.respond(200, json.dumps({
                "schema_version": 99,
                "provider": "darwin",
                "status": "ok",
                "synthetic": True,
                "station_crs": "CEY",
                "updates": []
            }).encode())

        elif port == 8787:
            self.respond(200, json.dumps({
                "schema_version": 1,
                "provider": "darwin",
                "status": "ok",
                "synthetic": True,
                "station_crs": "CEY",
                "updates": []
            }).encode())

        elif port == 8788:
            print("REDIRECT TARGET REACHED", flush=True)

            self.respond(200, json.dumps({
                "schema_version": 1,
                "provider": "darwin",
                "status": "ok",
                "synthetic": True,
                "station_crs": "CEY",
                "updates": []
            }).encode())


if __name__ == "__main__":
    import threading

    servers = []

    try:
        for port in range(8781, 8789):
            server = ThreadingHTTPServer(
                ("127.0.0.1", port), Handler
            )

            server.daemon_threads = True
            servers.append(server)

        for server in servers:
            threading.Thread(
                target=server.serve_forever,
                daemon=True
            ).start()

        print("READY", flush=True)

        threading.Event().wait()

    except KeyboardInterrupt:
        pass

    finally:
        for server in servers:
            server.server_close()
