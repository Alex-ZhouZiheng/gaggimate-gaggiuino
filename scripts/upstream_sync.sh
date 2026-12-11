#!/usr/bin/env bash
# From a clean checkout, run UPSTREAM_REF=<ref> scripts/upstream_sync.sh.
# On clean it leaves the merge checked out. Run git push origin sync/upstream-<label>.
# On conflict it aborts and records the remaining paths under OUT_DIR.
set -euo pipefail

UPSTREAM_URL=${UPSTREAM_URL:-https://github.com/jniebuhr/gaggimate.git}
: "${UPSTREAM_REF:?Set UPSTREAM_REF to an upstream tag, branch or commit}"
BASE_REF=${BASE_REF:-origin/main}
OUT_DIR=${OUT_DIR:-$(git rev-parse --git-path upstream-sync)}
mkdir -p "$OUT_DIR"
OUT_DIR=$(cd "$OUT_DIR" && pwd -P)
cd "$(git rev-parse --show-toplevel)"

git_dir=$(git rev-parse --absolute-git-dir)
if [[ $OUT_DIR == "$PWD" || ( $OUT_DIR == "$PWD/"* && $OUT_DIR != "$git_dir/"* ) ]]; then
    echo "Use an OUT_DIR outside the checkout or under its Git directory." >&2
    exit 1
fi
if [[ -n $(git status --porcelain) || -e $(git rev-parse --git-path MERGE_HEAD) ]]; then
    echo "Start with a clean checkout." >&2
    exit 1
fi

rm -f -- "$OUT_DIR/outcome"

# Accept a single source ref only. A fetch refspec with a destination can move local refs.
if [[ $UPSTREAM_REF == [-+^]* ]] || ! git check-ref-format "refs/upstream/$UPSTREAM_REF"; then
    printf 'Invalid upstream ref: %q\n' "$UPSTREAM_REF" >&2
    exit 1
fi
git fetch --no-tags "$UPSTREAM_URL" "$UPSTREAM_REF"
upstream=$(git rev-parse --verify 'FETCH_HEAD^{commit}')
base=$(git rev-parse --verify "${BASE_REF}^{commit}")
ancestor=$(git merge-base "$base" "$upstream")
case $UPSTREAM_REF in
    v*) label=$UPSTREAM_REF ;;
    *)  label=$(git rev-parse --short "$upstream") ;;
esac
branch=sync/upstream-$label
git check-ref-format --branch "$branch" >/dev/null

printf '%s\n' "$label" > "$OUT_DIR/label"
printf '%s\n' "$branch" > "$OUT_DIR/branch"
printf '%s\n' "$upstream" > "$OUT_DIR/upstream_sha"
printf '%s\n' "$base" > "$OUT_DIR/base_sha"
printf '%s\n' "$ancestor" > "$OUT_DIR/merge_base"
format='- %h %s'
case ${UPSTREAM_URL%.git} in
    https://github.com/jniebuhr/gaggimate)
        format='- [%h](https://github.com/jniebuhr/gaggimate/commit/%H) %s' ;;
esac
git log --format="$format" "$ancestor..$upstream" > "$OUT_DIR/commits.md"
# Include workflows touched and later reverted anywhere in the upstream history.
git log --full-history -m --format= --name-only --no-renames "$ancestor..$upstream" \
    -- .github/workflows/ | sed '/^$/d' | sort -u > "$OUT_DIR/workflows.txt"
: > "$OUT_DIR/conflicts.txt"

if [[ $ancestor == "$upstream" ]]; then
    outcome=up-to-date
elif git show-ref --verify --quiet "refs/remotes/origin/$branch"; then
    # The full-history checkout already fetched every origin branch.
    outcome=existing-branch
else
    start=$(git symbolic-ref --quiet --short HEAD || git rev-parse HEAD)
    restore() {
        if [[ -e $(git rev-parse --git-path MERGE_HEAD) ]]; then
            git merge --abort
        fi
        git switch --quiet "$start" 2>/dev/null || git switch --quiet --detach "$start"
    }
    trap restore EXIT
    git switch --detach "$base"
    if ! git merge --no-ff --no-commit "$upstream"; then
        # A failed merge is recoverable only when Git actually started a conflicted merge.
        [[ -e $(git rev-parse --git-path MERGE_HEAD) && -n $(git ls-files --unmerged) ]] || exit 1
    fi
    # Clear all index stages (including modify/delete conflicts), then restore the base tree.
    git rm -r --force --quiet --ignore-unmatch -- .github/workflows/
    git restore --source="$base" --staged --worktree -- .github/workflows/
    git diff --cached --quiet "$base" -- .github/workflows/
    git diff --name-only --diff-filter=U > "$OUT_DIR/conflicts.txt"
    if [[ -s $OUT_DIR/conflicts.txt ]]; then
        outcome=conflict
        git merge --abort
    else
        outcome=clean
        git commit -m "Merge upstream GaggiMate $label" -m "Upstream: $UPSTREAM_URL at $upstream"
        git diff --quiet "$base" HEAD -- .github/workflows/
        git switch -c "$branch"
    fi
fi
printf '%s\n' "$outcome" > "$OUT_DIR/outcome"
if [[ $outcome == clean ]]; then trap - EXIT; fi
