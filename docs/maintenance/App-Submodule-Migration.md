# Example app submodule migration

This record describes the completed extraction of `apps/example` into the
public `KokoOS-example` repository. Historical app commits were filtered from
the parent history in a disposable clone, current committed app changes were
preserved, and the resulting tree was compared before replacing the parent
directory with its pinned gitlink. The parent pointer and `.gitmodules` change
are pending the parent repository push.

The published app branch is `main` at commit `e09116e6491598aa35c75b34a168a48d51a5efa7`.
Its filtered history includes the app implementation and benchmark commits;
the migration added an Apache-2.0 license and a text-normalization policy.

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

Review and test the app in that temporary repository. The migrated tree was
published only after confirming the destination did not exist under the
authenticated account. The parent now records the exact pushed revision as a
gitlink and includes it in `.gitmodules`.

## Parent repository integration checklist

- [x] Add the verified remote URL to `.gitmodules` and pin the app gitlink.
- [x] Include Apache-2.0 `LICENSE` and LF checkout policy in the app repo.
- [x] Preserve historical app commits and compare the migrated tree (ignoring
  line-ending representation and generated caches) against the parent copy.
- [x] Build the selected app in host and ARM firmware; test SDK consumers,
  linker map/size and QEMU smoke execution.
- [x] Document recursive initialization, pinning and independent maintenance.
- [ ] Verify a fresh recursive clone and GitHub Actions after the parent push.
