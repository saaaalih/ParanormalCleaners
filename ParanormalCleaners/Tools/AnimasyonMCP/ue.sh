#!/bin/sh
# usage: ./ue.sh <toolset|-> <tool_name> '<json args>'
URL=http://localhost:8000/mcp
CT="Content-Type: application/json"
AC="Accept: application/json, text/event-stream"
SID=$(curl -s -D - -o /dev/null -H "$CT" -H "$AC" -X POST $URL \
  -d '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2024-11-05","capabilities":{},"clientInfo":{"name":"cc","version":"1"}}}' \
  | tr -d '\r' | grep -i '^mcp-session-id:' | sed 's/^[^:]*: *//')
curl -s -H "$CT" -H "$AC" -H "Mcp-Session-Id: $SID" -X POST $URL \
  -d '{"jsonrpc":"2.0","method":"notifications/initialized"}' >/dev/null
TS=""
[ "$1" != "-" ] && TS="\"toolset_name\":\"$1\","
ARGS=${3:-'{}'}
curl -s -H "$CT" -H "$AC" -H "Mcp-Session-Id: $SID" -X POST $URL \
  -d "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/call\",\"params\":{\"name\":\"call_tool\",\"arguments\":{$TS\"tool_name\":\"$2\",\"arguments\":$ARGS}}}"
