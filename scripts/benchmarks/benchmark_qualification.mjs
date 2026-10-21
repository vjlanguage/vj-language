const responseCountFields = [
  ["validatedResponseBodies", "response-body"],
  ["validatedResponseHeaders", "response-header"],
];

export function vjBenchmarkExecutionContract(application, bytes) {
  if (typeof application !== "string" || application.length === 0 || !Buffer.isBuffer(bytes)) {
    throw new Error("Execution contract requires an application path and its input bytes");
  }
  return {
    mode: bytes.subarray(0, 4).equals(Buffer.from("VJCP"))
      ? "checked-program-artifact" : "source-compiled",
    application,
  };
}

export function benchmarkRoundRejectionReasons(result, expectedResponses, executionContract = null) {
  const reasons = [];
  if (!result || typeof result !== "object") {
    return ["missing-run"];
  }
  if (!Number.isInteger(expectedResponses) || expectedResponses <= 0) {
    throw new Error("expectedResponses must be a positive integer");
  }
  if (result.equivalenceValidated !== true) {
    reasons.push("response-equivalence-not-validated");
  }
  for (const [field, label] of responseCountFields) {
    if (result[field] !== expectedResponses) {
      reasons.push(`${label}-count-mismatch`);
    }
  }
  if (typeof result.artifactSelectionEvidence !== "string" ||
      result.artifactSelectionEvidence === "unverified") {
    reasons.push("execution-path-unverified");
  }
  if (result.promotionWarmupRequired === true &&
      (result.promotionWarmupValidated !== true ||
       !Number.isSafeInteger(result.promotionWarmupRequests) || result.promotionWarmupRequests <= 0)) {
    reasons.push("promotion-warmup-not-symmetric-or-validated");
  }
  if (typeof result.executionMode !== "string" || result.executionMode === "unverified") {
    reasons.push("execution-mode-unverified");
  } else if (result.lane === "source") {
    const expectedMode = executionContract?.mode ?? "source-compiled";
    if (!["source-compiled", "checked-program-artifact"].includes(expectedMode)) {
      throw new Error("Unsupported ordinary VJ execution contract");
    }
    if (result.executionMode !== expectedMode) {
      reasons.push(expectedMode === "source-compiled"
        ? "source-lane-did-not-execute-source" : "artifact-input-did-not-execute-artifact");
    }
    if (expectedMode === "checked-program-artifact") {
      if (typeof executionContract.application !== "string" || executionContract.application.length === 0) {
        throw new Error("Artifact execution contract requires its application path");
      }
      if (result.cacheMode !== "explicit-artifact" ||
          result.artifactSelection !== "explicit-checked-program" ||
          result.artifactSelectionEvidence !== "cli-output") {
        reasons.push("explicit-artifact-admission-unverified");
      }
      const arguments_ = result.invocation?.arguments;
      if (!Array.isArray(arguments_) || arguments_.length < 2 || arguments_.length > 3 || arguments_[0] !== "run" ||
          arguments_.at(-1) !== executionContract.application ||
          arguments_.slice(1, -1).some(argument => !/^--sqlite-profile=[a-z-]+$/.test(argument))) {
        reasons.push("explicit-artifact-invocation-mismatch");
      }
    }
  } else if (result.lane === "node-equivalent" && result.executionMode !== "node-process") {
    reasons.push("node-lane-did-not-execute-node-process");
  }
  return reasons;
}

export function qualifyBenchmarkPairs(pairs, expectedResponses, executionContract = null) {
  return pairs.map(pair => {
    const vjReasons = benchmarkRoundRejectionReasons(pair.vj, expectedResponses, executionContract);
    const nodeReasons = benchmarkRoundRejectionReasons(pair.node, expectedResponses);
    if (pair.vj?.responseContractDigest && pair.node?.responseContractDigest &&
        pair.vj.responseContractDigest !== pair.node.responseContractDigest) {
      vjReasons.push("cross-runtime-response-contract-mismatch");
    }
    return {
      ...pair,
      qualified: vjReasons.length === 0 && nodeReasons.length === 0,
      rejectionReasons: {
        vj: vjReasons,
        node: nodeReasons,
      },
    };
  });
}

export function groupPairsByVjExecutionPath(pairs) {
  const groups = new Map();
  for (const pair of pairs) {
    const pathKey = pair.vj
      ? `${pair.vj.executionMode ?? "unverified"}:${pair.vj.cacheMode ?? "unverified"}` +
        (pair.vj.promotionWarmupRequired === true ? ":promoted" : ":ordinary")
      : "unclassified:unverified";
    const group = groups.get(pathKey) ?? [];
    group.push(pair);
    groups.set(pathKey, group);
  }
  return groups;
}

export function classifyRatioGate(metric, ratioSummary, minimumPairs = 10) {
  if (!ratioSummary || ratioSummary.n === 0 || !ratioSummary.confidence95) {
    return "Unknown";
  }
  if (!Number.isInteger(minimumPairs) || minimumPairs < 1) {
    throw new Error("minimumPairs must be a positive integer");
  }
  if (ratioSummary.n < minimumPairs) {
    return "Incomplete";
  }
  const { low, high } = ratioSummary.confidence95;
  if (!Number.isFinite(low) || !Number.isFinite(high)) {
    return "Unknown";
  }
  if (metric === "throughputRequestsPerSecond") {
    if (low >= 0.5) return "Pass";
    if (high < 0.5) return "Fail";
    return "Unstable";
  }
  if (low > 2.0) return "Fail";
  if (high <= 2.0) return "Pass";
  return "Unstable";
}
