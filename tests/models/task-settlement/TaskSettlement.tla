---------------- MODULE TaskSettlement ----------------
EXTENDS Naturals, TLC

CONSTANT ClearWaiterDependency
ASSUME ClearWaiterDependency \in BOOLEAN

VARIABLES hostState, waiterState, attached, scopeCancelled, queued,
          resumeOutcome, finalOutcome, settleCount, enqueueCount, runCount

vars == <<hostState, waiterState, attached, scopeCancelled, queued,
          resumeOutcome, finalOutcome, settleCount, enqueueCount, runCount>>

HostStates == {"Pending", "Fulfilled", "Failed"}
WaiterStates == {"Running", "Waiting", "Runnable", "Fulfilled", "Failed"}
Outcomes == {"None", "Success", "Failure", "Cancelled"}
FinalOutcomes == {"None", "Success", "Failure", "Cancelled"}

Init ==
    /\ hostState = "Pending"
    /\ waiterState = "Running"
    /\ attached = FALSE
    /\ scopeCancelled = FALSE
    /\ queued = FALSE
    /\ resumeOutcome = "None"
    /\ finalOutcome = "None"
    /\ settleCount = 0
    /\ enqueueCount = 0
    /\ runCount = 0

BeginAwait ==
    /\ waiterState = "Running"
    /\ hostState = "Pending"
    /\ attached = FALSE
    /\ runCount = 0
    /\ waiterState' = "Waiting"
    /\ attached' = TRUE
    /\ UNCHANGED <<hostState, scopeCancelled, queued, resumeOutcome,
                    finalOutcome, settleCount, enqueueCount, runCount>>

Settle(requestedOutcome) ==
    /\ requestedOutcome \in {"Success", "Failure"}
    /\ hostState = "Pending"
    /\ waiterState = "Waiting"
    /\ attached
    /\ settleCount = 0
    /\ LET effectiveOutcome ==
            IF scopeCancelled THEN "Cancelled" ELSE requestedOutcome
           terminalState ==
            IF effectiveOutcome = "Success" THEN "Fulfilled" ELSE "Failed"
       IN
            /\ hostState' = terminalState
            /\ settleCount' = settleCount + 1
            /\ waiterState' = "Runnable"
            /\ queued' = TRUE
            /\ resumeOutcome' = effectiveOutcome
            /\ enqueueCount' = enqueueCount + 1
            /\ IF ClearWaiterDependency
                  THEN attached' = FALSE
                  ELSE attached' = attached
    /\ UNCHANGED <<scopeCancelled, finalOutcome, runCount>>

RequestCancellation ==
    /\ waiterState = "Waiting"
    /\ ~scopeCancelled
    /\ scopeCancelled' = TRUE
    /\ UNCHANGED <<hostState, waiterState, attached, queued, resumeOutcome,
                    finalOutcome, settleCount, enqueueCount, runCount>>

ProcessCancellation ==
    /\ scopeCancelled
    /\ waiterState = "Waiting"
    /\ attached
    /\ waiterState' = "Runnable"
    /\ queued' = TRUE
    /\ resumeOutcome' = "Cancelled"
    /\ enqueueCount' = enqueueCount + 1
    /\ IF ClearWaiterDependency
          THEN attached' = FALSE
          ELSE attached' = attached
    /\ UNCHANGED <<hostState, scopeCancelled, finalOutcome, settleCount,
                    runCount>>

RunWaiter ==
    /\ waiterState = "Runnable"
    /\ queued
    /\ waiterState' = "Running"
    /\ queued' = FALSE
    /\ runCount' = runCount + 1
    /\ UNCHANGED <<hostState, attached, scopeCancelled, resumeOutcome,
                    finalOutcome, settleCount, enqueueCount>>

FinishWaiter ==
    /\ waiterState = "Running"
    /\ resumeOutcome \in {"Success", "Failure", "Cancelled"}
    /\ LET result ==
            IF scopeCancelled /\ resumeOutcome = "Success"
               THEN "Cancelled"
               ELSE resumeOutcome
       IN
            /\ finalOutcome' = result
            /\ waiterState' = IF result = "Success" THEN "Fulfilled" ELSE "Failed"
    /\ UNCHANGED <<hostState, attached, scopeCancelled, queued, resumeOutcome,
                    settleCount, enqueueCount, runCount>>

LateSettlement ==
    /\ scopeCancelled
    /\ waiterState = "Failed"
    /\ finalOutcome = "Cancelled"
    /\ ~attached
    /\ hostState = "Pending"
    /\ settleCount = 0
    /\ hostState' = "Failed"
    /\ settleCount' = 1
    /\ UNCHANGED <<waiterState, attached, scopeCancelled, queued,
                    resumeOutcome, finalOutcome, enqueueCount, runCount>>

DuplicateCompletion ==
    /\ hostState \in {"Fulfilled", "Failed"}
    /\ UNCHANGED vars

Next == BeginAwait \/ Settle("Success") \/ Settle("Failure")
        \/ RequestCancellation \/ ProcessCancellation \/ RunWaiter
        \/ FinishWaiter \/ LateSettlement \/ DuplicateCompletion

Spec == Init /\ [][Next]_vars

TypeOK ==
    /\ hostState \in HostStates
    /\ waiterState \in WaiterStates
    /\ attached \in BOOLEAN
    /\ scopeCancelled \in BOOLEAN
    /\ queued \in BOOLEAN
    /\ resumeOutcome \in Outcomes
    /\ finalOutcome \in FinalOutcomes
    /\ settleCount \in 0..1
    /\ enqueueCount \in 0..1
    /\ runCount \in 0..1

DependencyDetachedOnSettlement ==
    hostState \in {"Fulfilled", "Failed"} => ~attached

WaitingOwnsDependency ==
    (waiterState = "Waiting") <=> attached

RunnableIsQueuedWithOutcome ==
    (waiterState = "Runnable") <=> queued
    /\ (queued => resumeOutcome \in {"Success", "Failure", "Cancelled"})

WakeAndRunAtMostOnce ==
    /\ enqueueCount <= 1
    /\ runCount <= enqueueCount

OutcomeMatchesTerminalState ==
    /\ (finalOutcome = "Success" =>
          waiterState = "Fulfilled" /\ hostState = "Fulfilled")
    /\ (finalOutcome = "Failure" =>
          waiterState = "Failed" /\ hostState = "Failed")
    /\ (finalOutcome = "Cancelled" =>
          waiterState = "Failed" /\ scopeCancelled)

TerminalWaiterHasOneOutcome ==
    (waiterState \in {"Fulfilled", "Failed"}) <=>
        (finalOutcome \in {"Success", "Failure", "Cancelled"})

====
