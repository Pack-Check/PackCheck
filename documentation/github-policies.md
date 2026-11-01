# GitHub Security and Pull Request Policies

This document describes the review and collaboration policies for PackCheck.
These policies apply to this repository only.

## Issue reporting

Keep the repository's **Issues** feature enabled. Bug reports, feature
requests, and security reports should be filed from the **Issues** tab using
the matching template. Since this repository is private, issues are visible to
repository collaborators, not necessarily only code owners. GitHub does not
provide issue-specific access controls; limit repository access to the intended
code owners. Never include credentials, personal information, or live customer
data in an issue.

## Pull request and review policy

Apply these rules to the `main` branch:

- Changes must be proposed through a pull request; do not push directly to
  `main`.
- Only designated code owners should be granted repository access and
  participate in its pull requests.
- Every designated reviewer other than the PR author must approve before
  merging. If one of the three designated reviewers opens the PR, the other
  two must approve; otherwise all three must approve.
- If a PR is merged without all required approvals, add the `bypassowners` tag
  (GitHub PR label) and document the reason for bypassing the missing owners
  in the PR before merging.
- Get human approval before merging. A comment or "Changes requested" review
  is not an approval.
- Re-review after substantial changes and resolve review conversations before
  merging.

## Automatic review requests

The `Request pull request reviews` GitHub Actions workflow requests the three
designated human reviewers when a pull request is opened or reopened, except
the PR author because GitHub does not allow authors to review their own
pull requests. It requests Copilot code review for non-draft PRs and when a
draft is marked ready for review.

The workflow uses `pull_request_target` so it can request reviews in a private
repository without running the fork's code. It does not check out or execute
pull request code, and avoids duplicate requests to reviewers who have already
been requested or reviewed. Each human reviewer needs write access to this
repository. The workflow uses the `pull-requests: write` permission to request
reviews.

Copilot review is best-effort: if GitHub Copilot code review is unavailable or
disabled, the workflow reports a warning and continues. Copilot review is
advisory and does not replace human approval.

Copilot review is also instructed to look for breaking changes across the API,
MQTT and WebSocket contracts, database schema, configuration, and firmware.
Findings are advisory and should be confirmed by the code owners.

## Merge protection and CI

The review-request workflow only requests reviews; it does not verify that all
required approvals have arrived or block a merge. Before merging, confirm that
every designated reviewer other than the PR author has approved. Do not merge
early.

The review-request workflow runs when a PR is opened, independently of CI. The
CI workflow checks that every designated reviewer other than the PR author has
approved the latest commit before starting its frontend, backend, and firmware
jobs. It rechecks on approval changes and new commits; a new commit therefore
requires fresh approvals before CI starts for that revision. The CI jobs do not
run while approvals are pending. Pushes to `main` and manual CI runs do not
require a PR approval gate.

The `All CI checks` job completes only after all three CI jobs have succeeded.
**Do not merge unless `All CI checks` has succeeded. CI success is mandatory
and cannot be bypassed**, even when an approval bypass is documented with the
`bypassowners` label. If approvals are bypassed, document the reason and apply
that label; if CI has not succeeded, wait rather than merge.

GitHub does not enforce workflow results as a merge requirement for this
private repository on its current plan, so CI success and the approval-bypass
label/reason are manual merge requirements.

Use the issue templates for consistent reports. See
[the security policy](../SECURITY.md).
