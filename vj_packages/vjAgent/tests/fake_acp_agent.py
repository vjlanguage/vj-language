#!/usr/bin/env python3
"""Deterministic ACP v1 stdio peer for offline client tests."""

import json
import os
import sys
import time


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
    pending_cancel = False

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
            if mode == "early-exit":
                return
            if mode == "wrong-id":
                response(999, {"stopReason": "end_turn"})
                continue
            if mode == "malformed":
                sys.stdout.write("{invalid json}\n")
                sys.stdout.flush()
                continue
            if mode in ("permission", "permission-reject-always", "permission-no-reject"):
                pending_permission = 700
                options = [
                    {"optionId": "allow-1", "name": "Allow once", "kind": "allow_once"},
                ]
                if mode == "permission":
                    options.append({"optionId": "reject-1", "name": "Reject", "kind": "reject_once"})
                if mode == "permission-reject-always":
                    options.append({"optionId": "reject-always", "name": "Always reject", "kind": "reject_always"})
                send({
                    "jsonrpc": "2.0", "id": pending_permission,
                    "method": "session/request_permission",
                    "params": {
                        "sessionId": session_id,
                        "toolCall": {"toolCallId": "write-1", "title": "Write a file"},
                        "options": options,
                    },
                })
                continue
            if mode == "stderr-flood":
                sys.stderr.write("diagnostic\n" * 32768)
                sys.stderr.flush()
            update = {
                "jsonrpc": "2.0", "method": "session/update",
                "params": {
                    "sessionId": session_id,
                    "update": {
                        "sessionUpdate": "agent_message_chunk",
                        "content": {"type": "text", "text": "Hello, 世界"},
                    },
                },
            }
            if mode == "split-utf8":
                encoded = (json.dumps(update, ensure_ascii=False, separators=(",", ":")) + "\n").encode("utf-8")
                midpoint = encoded.index("世".encode("utf-8")) + 1
                os.write(sys.stdout.fileno(), encoded[:midpoint])
                time.sleep(0.02)
                os.write(sys.stdout.fileno(), encoded[midpoint:])
            else:
                send(update)
            response(pending_prompt, {"stopReason": "end_turn"})
            pending_prompt = None
        elif method == "session/cancel":
            if pending_prompt is not None:
                if mode == "permission-no-reject":
                    pending_cancel = True
                elif mode in ("permission", "permission-reject-always"):
                    return
                else:
                    response(pending_prompt, {"stopReason": "cancelled"})
                    pending_prompt = None
                    pending_permission = None
        elif pending_permission is not None and request_id == pending_permission:
            permission_outcome = message.get("result", {}).get("outcome", {})
            selected = permission_outcome.get("optionId")
            if mode == "permission-no-reject":
                if not pending_cancel or permission_outcome.get("outcome") != "cancelled":
                    return
                response(pending_prompt, {"stopReason": "cancelled"})
                pending_permission = None
                pending_prompt = None
                continue
            if mode == "permission" and (permission_outcome.get("outcome") != "selected" or selected != "reject-1"):
                return
            if mode == "permission-reject-always" and (permission_outcome.get("outcome") != "selected" or selected != "reject-always"):
                return
            send({
                "jsonrpc": "2.0", "method": "session/update",
                "params": {
                    "sessionId": session_id,
                    "update": {
                        "sessionUpdate": "agent_message_chunk",
                        "content": {"type": "text", "text": "denied"},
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
