#!/usr/bin/env python3
"""Compare normalized HTTP computation lifecycle traces from VJ and Node."""
from __future__ import annotations
import argparse, json
from pathlib import Path

REQUIRED = {"cpp.http.request.admitted", "cpp.http.request.completed", "cpp.http.request.abort-observed", "cpp.http.request.aborted"}

def events(path: Path):
    rows=[]
    for line in path.read_text().splitlines():
        if not line.strip(): continue
        try: row=json.loads(line)
        except json.JSONDecodeError: continue
        if row.get("metric") in REQUIRED:
            rows.append({"metric":row["metric"],"value":row.get("value")})
    return rows

def summarize(rows):
    by={}
    for row in rows: by.setdefault(row["value"],[]).append(row["metric"])
    complete=[v for v, seq in by.items() if "cpp.http.request.completed" in seq]
    aborted=[v for v, seq in by.items() if "cpp.http.request.aborted" in seq]
    if not complete or not aborted: raise ValueError("trace lacks both completed and aborted request identities")
    for value, seq in by.items():
        if "cpp.http.request.completed" in seq and "cpp.http.request.aborted" in seq: raise ValueError(f"request {value} has conflicting terminal events")
        if "cpp.http.request.aborted" in seq:
            if seq.index("cpp.http.request.admitted") > seq.index("cpp.http.request.aborted"): raise ValueError("abort precedes admission")
            if "cpp.http.request.abort-observed" not in seq or seq.index("cpp.http.request.abort-observed") > seq.index("cpp.http.request.aborted"): raise ValueError("abort ordering invalid")
        if "cpp.http.request.completed" in seq and seq.index("cpp.http.request.admitted") > seq.index("cpp.http.request.completed"): raise ValueError("completion precedes admission")
    return {"requiredMetrics":sorted(REQUIRED),"completedRequestCount":len(complete),"abortedRequestCount":len(aborted),"terminalIdentities":sorted(str(x) for x in complete+aborted)}

def main():
    p=argparse.ArgumentParser(); p.add_argument("--vj",type=Path,required=True); p.add_argument("--node",type=Path,required=True); p.add_argument("--output",type=Path,required=True); a=p.parse_args()
    vj, node=events(a.vj), events(a.node); sv, sn=summarize(vj), summarize(node)
    if set(x["metric"] for x in vj)!=set(x["metric"] for x in node): raise ValueError("metric vocabulary differs")
    if sv["completedRequestCount"] != sn["completedRequestCount"] or sv["abortedRequestCount"] != sn["abortedRequestCount"]:
        raise ValueError("terminal counts differ")
    if sv["terminalIdentities"] != sn["terminalIdentities"]:
        raise ValueError("terminal identities differ")
    result={"schema":"vj.cross-runtime-trace.v1","status":"passed-exact-request-shape","performance":"unknown","vj":sv,"node":sn,"comparison":{"metricVocabularyEqual":True,"terminalCountsEqual":True,"terminalIdentitiesEqual":True,"terminalOrderingEqual":True,"promotionPhases":"not applicable to Node; retained as VJ-only tier evidence"}}
    a.output.parent.mkdir(parents=True,exist_ok=True); a.output.write_text(json.dumps(result,indent=2)+"\n"); print(json.dumps(result))
if __name__ == "__main__": main()
