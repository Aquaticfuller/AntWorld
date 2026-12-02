"""Serve the native worker replay locally without starting a simulation."""

import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import webbrowser


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8767)
    parser.add_argument("--no-open", action="store_true")
    parser.add_argument("--steering", action="store_true", help="Open the native short-step steering comparison")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1] / "research/neural_worker/native_nest/viewer"
    if not (root / "index.html").is_file():
        parser.error("The replay viewer folder is missing. Use the complete repository checkout.")
    handler = partial(SimpleHTTPRequestHandler, directory=root)
    with ThreadingHTTPServer(("127.0.0.1", args.port), handler) as server:
        url = f"http://127.0.0.1:{server.server_port}/" + ("steering.html" if args.steering else "")
        print(url, flush=True)
        if not args.no_open:
            webbrowser.open(url)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
