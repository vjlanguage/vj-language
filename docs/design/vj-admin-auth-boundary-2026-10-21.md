# VJ Blog admin authentication boundary

`lookupAuthenticatedUser` serves the session response with profile fields.
`lookupAuthorizedUser` is a separate narrow query for admin guards. Both verify
the signed bearer token and recheck user identity, active status, role, and
`auth_version` on every request. Keep the admin projection narrow so guards do
not materialize a user response they discard.

Owners: [`authLoginRoutes.vj`](../../vjblog/src/api/authLoginRoutes.vj),
[`adminCommentRoutes.vj`](../../vjblog/src/api/adminCommentRoutes.vj), and the
[service correctness gate](../../scripts/checks/product/check_vj_service_correctness.py).
The gate covers forged tokens, inactive/version-changed accounts, admin-read
responses, and side-effect rejection.
