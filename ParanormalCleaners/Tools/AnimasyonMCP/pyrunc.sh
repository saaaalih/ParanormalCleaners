#!/bin/sh
ARGS=$(python -c "import json,sys;print(json.dumps({'script':open(sys.argv[1],encoding='utf-8').read()}))" "$1")
sh ue.sh editor_toolset.toolsets.programmatic.ProgrammaticToolset execute_tool_script "$ARGS" \
  | python -c "
import sys,json
for line in sys.stdin.read().splitlines():
    line=line.strip()
    if not line.startswith('data: '): continue
    o=json.loads(line[6:])
    c=o.get('result',{}).get('content',[{}])[0].get('text','')
    try:
        d=json.loads(c)
        v=d.get('returnValue',d)
        if isinstance(v,str):
            try: v=json.loads(v)
            except Exception: pass
        print(json.dumps(v,indent=None,ensure_ascii=False)[:12000])
    except Exception:
        print(c[:12000])
"
