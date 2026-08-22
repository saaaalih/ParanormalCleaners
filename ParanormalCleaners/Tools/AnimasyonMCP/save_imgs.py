import sys, json, base64, os, re
out_dir = sys.argv[1] if len(sys.argv) > 1 else "shots"
os.makedirs(out_dir, exist_ok=True)
raw = sys.stdin.read()
payload = None
for line in raw.splitlines():
    line = line.strip()
    if line.startswith("data: "):
        payload = json.loads(line[6:])
res = payload["result"]["content"][0]["text"]
try:
    v = json.loads(res)
    v = v.get("returnValue", v)
    if isinstance(v, str):
        v = json.loads(v)
except Exception:
    print(res[:2000]); sys.exit()

def walk(node, path):
    if isinstance(node, dict):
        if "data" in node and "mimeType" in node:
            fn = os.path.join(out_dir, path + ".png")
            with open(fn, "wb") as f:
                f.write(base64.b64decode(node["data"]))
            return os.path.abspath(fn)
        return {k: walk(x, path + "_" + k) for k, x in node.items()}
    if isinstance(node, list):
        return [walk(x, path + "_%d" % i) for i, x in enumerate(node)]
    return node

print(json.dumps(walk(v, "img"), indent=1, ensure_ascii=False)[:3000])
