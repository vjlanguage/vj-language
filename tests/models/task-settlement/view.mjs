export const title = "A pending host Task wakes its async waiter exactly once";

export const state = (v) => {
  if (v.waiterState === "Running" && v.resumeOutcome === "None") return "Async waiter is running";
  if (v.waiterState === "Waiting") {
    return v.scopeCancelled
      ? "Cancellation requested; waiter still attached"
      : "Async waiter attached to pending host Task";
  }
  if (v.waiterState === "Runnable") {
    return `Waiter queued with ${v.resumeOutcome.toLowerCase()} outcome`;
  }
  if (v.waiterState === "Running") {
    return "Scheduler resumed the waiter";
  }
  if (v.waiterState === "Fulfilled") return "Waiter completed successfully";
  if (v.finalOutcome === "Cancelled") {
    return v.hostState === "Pending"
      ? "Waiter cancelled while host Task is pending"
      : "Waiter and host Task are cancelled";
  }
  if (v.waiterState === "Failed") return `Waiter completed with ${v.finalOutcome.toLowerCase()}`;
  return String(v.waiterState);
};

export const step = (_action, from, to) => {
  if (from.waiterState === "Running" && to.waiterState === "Waiting") {
    return "Async function awaits the host Task";
  }
  if (!from.scopeCancelled && to.scopeCancelled) return "Host requests cancellation";
  if (from.waiterState === "Waiting" && to.waiterState === "Runnable") {
    return to.resumeOutcome === "Cancelled"
      ? "Cancellation pump detaches and queues the waiter"
      : "Host settlement detaches and queues the waiter";
  }
  if (from.hostState === "Pending" && to.hostState !== "Pending") {
    return `Host Task settles ${to.hostState.toLowerCase()}`;
  }
  if (from.waiterState === "Runnable" && to.waiterState === "Running") {
    return "Owner scheduler resumes the waiter";
  }
  if (from.waiterState === "Running" && to.waiterState !== "Running") {
    return `Waiter settles ${to.finalOutcome.toLowerCase()}`;
  }
  return null;
};
