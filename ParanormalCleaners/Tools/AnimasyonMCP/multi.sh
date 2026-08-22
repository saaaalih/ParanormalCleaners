#!/bin/sh
# reads lines "<toolset>|<tool>|<args>" from stdin, runs all in ONE mcp session
URL=http://localhost:8000/mcp
CT="Content-Type: application/json"
AC="Accept: application/json, text/event-stream"
SID=$(curl -s -D - -o /dev/null -H "$CT" -H "$AC" -X POST $URL \
  -d '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2024-11-05","capabilities":{},"clientInfo":{"name":"cc","version":"1"}}}' \
  | tr -d '\r' | grep -i '^mcp-session-id:' | sed 's/^[^:]*: *//')
curl -s -H "$CT" -H "$AC" -H "Mcp-Session-Id: $SID" -X POST $URL -d '{"jsonrpc":"2.0","method":"notifications/initialized"}' >/dev/null
i=10
while IFS='|' read -r TS TOOL ARGS; do
  [ -z "$TOOL" ] && continue
  i=$((i+1))
  printf '### %s %s\n' "$TOOL" "$ARGS"
  curl -s -H "$CT" -H "$AC" -H "Mcp-Session-Id: $SID" -X POST $URL \
    -d "{\"jsonrpc\":\"2.0\",\"id\":$i,\"method\":\"tools/call\",\"params\":{\"name\":\"call_tool\",\"arguments\":{\"toolset_name\":\"$TS\",\"tool_name\":\"$TOOL\",\"arguments\":$ARGS}}}" \
    | sed 's/^data: //' | tr -d '\n'
  printf '\n'
done
