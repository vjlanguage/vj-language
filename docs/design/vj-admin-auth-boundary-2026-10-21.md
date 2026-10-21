# VJ Blog Admin Authentication Boundary

## Decision

Separate authentication state validation from session response construction.
Admin read routes need only an authorization result; the session endpoint still
constructs and serializes the public user object. Both paths use one shared
lookup that verifies the bearer token, reads the current user row, and checks
`is_active`, role, and `auth_version` on every request.

## Invariants

- A valid admin read request performs the same token, signature, expiry, role,
  active-account, and `auth_version` checks as the session endpoint.
- Revocation or role changes take effect on the next request; no token or user
  state cache is introduced.
- Session response status, headers, body fields, and failure messages remain
  unchanged.
- Admin routes do not construct or serialize a user response that they discard.
- Database failures keep the existing response contract and do not become an
  authorization success.

## Boundary and failure handling

The shared lookup returns an admitted status, error code/message, and the user
row needed by the session route. The admin authorization wrapper maps failures
to the existing JSON error response and returns an empty successful response
only to the internal route guard. No host effect, scheduler, cancellation, or
shutdown ownership changes.

## Acceptance

1. Existing auth and admin route tests pass.
2. The current full replacement correctness gate is rerun for HTTP and the
   complete Blog source/program/AOT lanes.
3. Admin-read response status, body, headers, and side effects match Node.js.
4. A diagnostic component profile shows reduced discarded session-body work;
   performance scoring remains separate until the complete rerun is current.
