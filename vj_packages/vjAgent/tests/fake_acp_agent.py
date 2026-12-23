#!/usr/bin/env python3
"""Deterministic ACP v1 stdio peer for offline client tests."""

import json
import sys


def send(message):
    sys.stdout.write(json.dumps(message, ensure_ascii=False, separators=(",", ":")) + "\n")
    sys.stdout.flush()


def response(request_id, result):
    send({"jsonrpc": "2.0", "id": request_id, "result": result})


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else "normal"
    session_id = "fake-session-1"
    pending_permission = None
    pending_prompt = None

    for line in sys.stdin:
        message = json.loads(line)
        method = message.get("method")
        request_id = message.get("id")

        if method == "initialize":
            protocol_version = 2 if mode == "wrong-version" else 1
            response(request_id, {
                "protocolVersion": protocol_version,
                "agentCapabilities": {},
                "authMethods": [],
                "agentInfo": {"name": "vj-test-agent", "version": "1.0.0"},
            })
        elif method == "session/new":
            response(request_id, {"sessionId": session_id})
        elif method == "session/prompt":
            pending_prompt = request_id
            if mode == "malformed":
                sys.stdout.write("{invalid json}\n")
                sys.stdout.flush()
                continue
            if mode == "permission":
                pending_permission = 700
                send({
                    "jsonrpc": "2.0", "id": pending_permission,
                    "method": "session/request_permission",
                    "params": {
                        "sessionId": session_id,
                        "toolCall": {"toolCallId": "write-1", "title": "Write a file"},
                        "options": [
                            {"optionId": "allow-1", "name": "Allow once", "kind": "allow_once"},
                            {"optionId": "reject-1", "name": "Reject", "kind": "reject_once"},
                        ],
                    },
                })
                continue
            send({
                "jsonrpc": "2.0", "method": "session/update",
                "params": {
                    "sessionId": session_id,
                    "update": {
                        "sessionUpdate": "agent_message_chunk",
                        "content": {"type": "text", "text": "Hello, 世界"},
                    },
                },
            })
            response(pending_prompt, {"stopReason": "end_turn"})
            pending_prompt = None
        elif method == "session/cancel":
            if pending_prompt is not None:
                response(pending_prompt, {"stopReason": "cancelled"})
                pending_prompt = None
                pending_permission = None
        elif pending_permission is not None and request_id == pending_permission:
            selected = message.get("result", {}).get("outcome", {}).get("optionId")
            text = "allowed" if selected == "allow-1" else "denied"
            send({
                "jsonrpc": "2.0", "method": "session/update",
                "params": {
                    "sessionId": session_id,
                    "update": {
                        "sessionUpdate": "agent_message_chunk",
                        "content": {"type": "text", "text": text},
                    },
                },
            })
            response(pending_prompt, {"stopReason": "end_turn"})
            pending_permission = None
            pending_prompt = None
        elif method is not None and request_id is not None:
            send({
                "jsonrpc": "2.0", "id": request_id,
                "error": {"code": -32601, "message": "Method not found"},
            })


if __name__ == "__main__":
    main()
