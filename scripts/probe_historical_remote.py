#!/usr/bin/env python3
"""Read-only Hugging Face feasibility probe; no full corpus download.
Run manually with Python 3.11+. No credentials, no automatic CI.
"""
import json
import time
import urllib.parse
import urllib.request

DATASET = "takara-ai/poker_hands"
SERVER = "https://datasets-server.huggingface.co/"
# Operational safety limit, not a strategic parameter: at most 2 MiB per reply.
MAX_BYTES = 2 * 1024 * 1024

def get(url):
    started = time.monotonic()
    with urllib.request.urlopen(url, timeout=30) as response:
        payload = response.read(MAX_BYTES + 1)
        if len(payload) > MAX_BYTES:
            raise ValueError("Response exceeds probe budget")
    print(json.dumps({"url": url, "response_bytes": len(payload),
                      "seconds": time.monotonic()-started}))
    return json.loads(payload)

def endpoint(name, **kwargs):
    return SERVER + name + "?" + urllib.parse.urlencode({"dataset": DATASET, **kwargs})

def main():
    meta = get("https://huggingface.co/api/datasets/" + DATASET)
    print("Source revision:", meta.get("sha"))
    splits = get(endpoint("splits"))
    for split in splits["splits"]:
        config, name = split["config"], split["split"]
        result = get(endpoint("rows", config=config, split=name, offset=0, length=1))
        print(json.dumps({"config": config, "split": name,
                          "reported_rows": result.get("num_rows_total"),
                          "features": result.get("features"),
                          "sample_keys": list(result["rows"][0]["row"]) if result["rows"] else []}))
    print("Metadata/sample only: no inferred professional identities or action frequencies.")

if __name__ == "__main__":
    main()
