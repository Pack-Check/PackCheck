# GitHub Security and Pull Request Policies

This document describes the review and collaboration policies for PackCheck.
These policies apply to this repository only.

## Issue reporting

Keep the repository's **Issues** feature enabled. Bug reports, feature
requests, and security reports should be filed from the **Issues** tab using
the matching template. This repository is public, so issues and their contents
are publicly visible. Never include credentials, personal information, or live
customer data in an issue.

## Pull request and review policy

Apply these rules to the `main` branch:

- Changes must be proposed through a pull request; do not push directly to
  `main`.
- Limit repository write access to maintainers and designated code owners.
- Designated reviewers are requested automatically on pull requests.
- At least one designated code owner other than the PR author must approve
  before merging.
- Approval of the latest push is required; new commits dismiss stale approvals.
- Resolve all review conversations before merging, and re-review substantial
  changes.

## Automatic review requests

The `Request pull request reviews` GitHub Actions workflow requests the three
designated human reviewers when a pull request is opened or reopened, except
the PR author because GitHub does not allow authors to review their own
pull requests. It requests Copilot code review for non-draft PRs and when a
draft is marked ready for review. The repository is public.

The workflow uses `pull_request_target` to request reviews without running
pull-request code. It does not check out or execute that code, and avoids
duplicate requests to reviewers who have already been requested or reviewed.
Each human reviewer needs write access to this repository. The workflow uses
the `pull-requests: write` permission to request reviews.

Copilot review is best-effort: if GitHub Copilot code review is unavailable or
disabled, the workflow reports a warning and continues. Copilot review is
advisory and does not replace human approval.

Copilot review is also instructed to look for breaking changes across the API,
MQTT and WebSocket contracts, database schema, configuration, and firmware.
Findings are advisory and should be confirmed by the code owners.

## Merge protection and CI

The active [main branch ruleset](https://github.com/Pack-Check/PackCheck/rules/26303855)
requires one approving review, a code owner review, approval of the latest
push, and resolution of review conversations. Stale approvals are dismissed
when new commits are pushed. No bypass actors are configured.

CI validates test locations and runs the checks for components changed by the
pull request. GitHub may hold a workflow run for maintainer approval before it
executes; while pending, it has no pass/fail result. A maintainer must approve
such a run before its tests can complete. The ruleset does not list the normal
CI workflow jobs as required status checks; its code-quality and code-scanning
rules are configured separately.

Reviewer approval and the other ruleset requirements are enforced. Workflow
results are not listed as required status checks in the current ruleset.

## Test placement and execution

Automated tests must live under their component's approved test path:

- Frontend: `frontend/src/test/`; test source files must use `.test.*`
  filenames.
- Backend Java: `backend/src/test/java/`; test source files must use
  `*Test.java` filenames. Fixtures and other non-executable resources may live
  under `backend/src/test/resources/`.
- Firmware: `firmware/test/`; Python test sources must use `test_*.py`
  filenames, and host C++ test sources under `host/` must use `test_*.cpp`.
  Nested test directories are supported.

Do not add tests outside these paths or use `__tests__` directories. CI fails
when tracked test sources are outside their component's approved path or when
source files inside an approved test path do not follow the component's
filename convention. Non-source fixtures and configuration files are not
subject to source filename rules. When a component changes, CI runs its
complete test suite; firmware CI discovers Python tests from tracked files.

Use the issue templates for consistent reports. See
[the security policy](../SECURITY.md).
