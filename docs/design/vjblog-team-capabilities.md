# VJ Blog team capabilities

VJ Blog currently provisions Administrators and Editors. Administrators
manage accounts, site settings, and plugins. Both roles can edit and publish
site content and moderate comments. Comment data export and erasure require
an Administrator. Working copies belong to the authenticated account that
created them.

Administrators can reset an account password. A successful reset invalidates
the account's existing access and refresh tokens. Administrators who reset
their own password return to the sign-in screen.

The team workflow adds an Author role for contributors who prepare articles
for review. Existing Administrators and Editors retain their capabilities.
New contributors can be assigned the Author role when their access should
be limited to their own writing.

| Capability | Author | Editor | Administrator |
| --- | --- | --- | --- |
| Create articles | Own drafts | Yes | Yes |
| List, read, and edit unpublished articles | Own drafts and returned articles | All articles | All articles |
| Submit an article for review | Own drafts | Yes | Yes |
| Return, approve, publish, schedule, or archive | | Yes | Yes |
| Preview unpublished articles and inspect revisions | Own articles | All articles | All articles |
| Restore an article revision | Own editable drafts | Yes | Yes |
| Move to Trash or recover | Own unpublished drafts | Yes | Yes |
| Permanently delete articles | | Yes | Yes |
| Create, edit, publish, or reorder pages | | Yes | Yes |
| Preview and insert shared Markdown templates | Yes | Yes | Yes |
| Create, edit, or delete shared Markdown templates | | Yes | Yes |
| Assign existing categories and tags | Own editable articles | Yes | Yes |
| Manage categories and tags | | Yes | Yes |
| Upload media and use the library | Upload and select images for own drafts | Yes | Yes |
| Replace or delete shared media | | Yes | Yes |
| Moderate comments and publish replies | | Yes | Yes |
| Export or erase comment data | | | Yes |
| Manage users, site settings, and plugins | | | Yes |

## Ownership and state

Article ownership uses the author account ID assigned by the server. An
unassigned article remains accessible to Editors and Administrators.
Deactivation invalidates the account's sessions and leaves its work
available to the publishing team.

Authors can edit an owned article while it is a draft or returned for
changes. Submitting it freezes that author's edits until a reviewer returns
it. Review approval and publication are separate transitions. The public
article API, search, feeds, sitemap, and navigation derive visibility from
the publication state. Review activity records the actor and transition.

An Author can create a working copy for their own editable article and
inspect that article's revision history. Restoring a revision is an edit
and must keep the article in a state the Author can edit. It cannot restore
an earlier publication state or change ownership.

## API enforcement

Authenticate the actor on the server and apply ownership before pagination,
counts, or loading the editor payload. Check the same capability on direct
read, preview, edit, revision, restore, Trash, recovery, and batch routes.
Each batch item uses the same permission check as a single edit. Validate
ownership, publication state, and the expected content version in the
mutation transaction.

The existing database and JWT role validation accept only `admin` and
`editor`. Add `author` to both boundaries before exposing account creation
for that role. That release needs an upgrade check with existing accounts
and live-session revocation when a role changes.

## Acceptance

Use two Authors, an Editor, and an Administrator. Verify that each Author can
find and edit their own draft, cannot list or retrieve the other Author's
unpublished article, and cannot use any editor or batch route to publish it.
Exercise direct preview, revision reads and restore, Trash and recovery,
and an ownership check after a review-state change. Verify that the Editor
can review both articles and that account administration remains restricted
to the Administrator.

## Private attachment delivery

Document visibility controls access to the post or page. Existing media is
shared and may be embedded elsewhere. Changing a document to private does
not change its media URLs. A file requiring restricted access must be
uploaded as a private attachment with a new object key.

Store private attachments under the `.private/` child of the configured OSS
prefix and associate
each attachment with its owning document. Public media routes must reject
that namespace before reading or signing an object. The public OSS
adapter's key grammar excludes dot-prefixed directories. Its integration
test checks this boundary for signed redirects and streamed reads. A
temporary object in the production OSS prefix accepted the private ACL and
returned byte-identical data through the authenticated SDK. An unsigned
request through `oss.vjlang.com` returned HTTP 403. HEAD confirmed deletion
of the temporary object. Check the document's
read permission for each private download and return `Cache-Control:
private, no-store`. Keep private bytes on an authenticated delivery path,
including images in the editor and private reader. The current client holds
its bearer token in the auth worker, so a plain image URL cannot authenticate
these requests. For inline images, have the worker fetch the authorized
bytes and give the reader a temporary browser object URL. Revoke it when
the reader closes or the session ends.

For the initial implementation, restrict new private attachments to saved
private posts and pages managed by Editors and Administrators. Prevent
public publication while the document references private attachments and
require the publisher to remove or replace those references. Public
references, revisions, export, and restore must preserve the attachment's
visibility and ownership. Backup verification must confirm that the
restored private key is readable through the authenticated path only.

Acceptance uses a published private document, an anonymous session, and
an Author session. Check the body image, direct file request, attempted
public media path, denied publication, and access after sign-out. Include an
existing public attachment used by both public and private content to
verify its published references continue to resolve.
