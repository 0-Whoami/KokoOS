# Example app submodule migration

This procedure is prepared for the future extraction of `apps/example` into
`KokoOS-example`. It does not create a remote repository or push any content.

## Preserve the parent history and current work

Run these commands from a cleanly identified KokoOS checkout after GitHub CLI
authentication is available. Do not use a remote URL until the account and
repository have been verified. Public visibility was selected by the project
owner.

```sh
gh auth status --hostname github.com
gh repo view 0-Whoami/KokoOS-example
```

If the repository exists, stop and inspect it; do not replace or overwrite it.
If it does not exist, create it only after confirming that the account lookup
was authenticated and returned “not found”:

```sh
gh repo create 0-Whoami/KokoOS-example --public --description "KokoOS example application"
```

Before transforming history, save the current app-only working changes outside
the checkout. Include untracked files if there are any; `git diff` alone does
not include untracked files.

```sh
git status --short -- apps/example
git diff --binary HEAD -- apps/example > /tmp/kokoos-example-worktree.patch
```

In a temporary clone, use `git-filter-repo` (install it if needed) to retain
every commit that touched the app and rewrite the historical prefix to the new
repository root. This leaves the parent checkout and its history untouched:

```sh
git clone --no-local . /tmp/KokoOS-example-migration
git -C /tmp/KokoOS-example-migration filter-repo \
  --path apps/example/ --path-rename apps/example/:
```

If `git-filter-repo` is unavailable, the bundled but deprecated Git
`filter-branch` command can be used only in that disposable clone:

```sh
FILTER_BRANCH_SQUELCH_WARNING=1 git -C /tmp/KokoOS-example-migration \
  filter-branch --force --prune-empty --subdirectory-filter apps/example -- --all
```

Review the rewritten log and tree before applying the saved working changes:

```sh
git -C /tmp/KokoOS-example-migration log --oneline --all --decorate
git -C /tmp/KokoOS-example-migration ls-tree -r --name-only HEAD
```

Apply the patch in the temporary repository, accounting for the stripped
`apps/example/` prefix. Resolve patch failures manually by comparing the live
parent app against the temporary tree; never discard either version.

```sh
git -C /tmp/KokoOS-example-migration apply -p3 \
  /tmp/kokoos-example-worktree.patch
cp LICENSE /tmp/KokoOS-example-migration/LICENSE
git -C /tmp/KokoOS-example-migration status --short
```

Review and test the app in that temporary repository. Do not commit or push it
without the project owner's separate approval. Once approved, publish the
history-preserving repository, record its exact commit as the gitlink, update
`.gitmodules`, app-selection/build/SDK/CI rules and documentation, then verify
fresh recursive clones and app build/link behavior. Do not use `git rm` or
replace the parent directory until the preserved app repository and its pinned
revision have been independently verified.

## Parent repository integration checklist

- Add only the verified remote URL to `.gitmodules` and add the app as a pinned
  gitlink; do not invent or guess a URL.
- Include an Apache-2.0 `LICENSE` in the extracted app repository and verify
  that the pinned app revision contains it before adding the gitlink.
- Make `apps-fetch APPS=example` initialize only that path and preserve helpful
  errors for missing or invalid selections.
- Verify selected app builds with parallel and clean builds, and verify the
  app's source/build outputs do not mutate shared SDK or kernel outputs.
- Exercise SDK consumer, ARM firmware, map/size, QEMU and workflow paths with
  the initialized submodule.
- Ensure docs describe initialization, revision pinning and independent app
  maintenance.
