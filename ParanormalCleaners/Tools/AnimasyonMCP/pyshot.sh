#!/bin/sh
ARGS=$(python -c "import json,sys;print(json.dumps({'script':open(sys.argv[1],encoding='utf-8').read()}))" "$1")
sh ue.sh editor_toolset.toolsets.programmatic.ProgrammaticToolset execute_tool_script "$ARGS" | python save_imgs.py "${2:-shots}"
