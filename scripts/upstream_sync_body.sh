#!/usr/bin/env bash
# Build the Markdown sent by upstream-sync.yml using its environment and OUT_DIR.
set -euo pipefail
# shellcheck source=scripts/upstream_safety_report.sh
source "$(dirname -- "$0")/upstream_safety_report.sh"

mkdir -p "$OUT_DIR"
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
path_bytes=1e30

issue_header() {
    echo "Outcome: $OUTCOME"
    echo
    printf 'Upstream range: %s..%s\n' "$(cat "$OUT_DIR/merge_base")" "$(cat "$OUT_DIR/upstream_sha")"
    echo
}

issue_footer() {
    echo
    if [[ -s $OUT_DIR/workflows.txt ]]; then
      echo '### Upstream workflow changes not taken'
      echo '```text'
      limited_list "$OUT_DIR/workflows.txt" 1e30 "$path_bytes" ""
      echo '```'
      echo
    fi
    if [[ -s $OUT_DIR/conflicts.txt ]]; then
      echo '### Conflicted files'
      echo '```text'
      limited_list "$OUT_DIR/conflicts.txt" 1e30 "$path_bytes" ""
      echo '```'
    else
      echo 'The merge is clean and keeps the workflows from main. GitHub refused the token push because upstream commits in the range touch workflow files.'
    fi
    echo
    echo '### Complete the sync locally'
    echo '```bash'
    echo 'git fetch origin'
    echo 'git switch main && git pull --ff-only'
    printf 'UPSTREAM_REF=%q UPSTREAM_URL=%q scripts/upstream_sync.sh\n' "$UPSTREAM_REF" "$UPSTREAM_URL"
    if [[ $OUTCOME == conflict ]]; then
      echo '# The script aborted the conflict. Restart the same merge for resolution.'
      printf 'git switch -c %q origin/main\n' "$BRANCH"
      printf 'git merge --no-ff --no-commit %q\n' "$(cat "$OUT_DIR/upstream_sha")"
      echo 'git rm -r --force --ignore-unmatch -- .github/workflows/'
      echo 'git restore --source=origin/main --staged --worktree -- .github/workflows/'
      echo '```'
      echo
      echo 'Resolve the remaining conflicted files listed above. After reviewing the resolutions, stage them and complete the merge.'
      echo
      echo '```bash'
      echo 'git add -A'
      printf 'git diff --cached --quiet origin/main -- .github/workflows/ && git commit -m %q && git push origin %q\n' "Merge upstream GaggiMate $LABEL" "$BRANCH"
    else
      printf 'git push origin %q\n' "$BRANCH"
    fi
    echo '```'
    echo
    echo 'Dispatch the sync again with the same upstream repo and ref, or wait for Monday if this is the latest upstream release. The workflow resumes at the build and opens the PR.'
}

pr_footer() {
    if [[ -s $scratch/workflows ]]; then
        printf '\n### Upstream workflow changes not taken\n```text\n'
        limited_list "$scratch/workflows" 1e30 "$path_bytes" ""
        echo '```'
    fi
    printf '\nFirmware build: [%s](%s)\n' "$BUILD_RESULT" "$RUN_URL"
    printf '\nThis PR must not be merged before review and machine testing (#23).\n'
}

mode=${1:?Expected pr or issue}
case $mode in
    pr)
        base=refs/remotes/origin/main
        tip=refs/remotes/origin/$BRANCH
        repo=https://github.com/$GITHUB_REPOSITORY
        commits=$scratch/commits
        format='- %h %s'
        if [[ $UPSTREAM_REPO == jniebuhr/gaggimate ]]; then
            format='- [%h](https://github.com/jniebuhr/gaggimate/commit/%H) %s'
        fi
        git log --no-merges --format="$format" "$base..$tip" -- > "$commits"
        # Comparing the sync merge to its upstream parent would list the port's own workflows.
        git log --full-history --diff-merges=first-parent --format= --name-only --no-renames \
            "$base..$tip" -- .github/workflows/ | sed '/^$/d' | sort -u > "$scratch/workflows"
        {
            if [[ -n ${RELEASE_URL:-} ]]; then printf 'Upstream release: %s\n\n' "$RELEASE_URL"; fi
            printf '### Commits on the sync branch\n\n'
        } > "$scratch/header"
        ;;
    issue)
        base=$(cat "$OUT_DIR/merge_base")
        tip=$(cat "$OUT_DIR/upstream_sha")
        repo=https://github.com/$UPSTREAM_REPO
        commits=$OUT_DIR/commits.md
        issue_header > "$scratch/header"
        ;;
    *) echo 'Expected pr or issue' >&2; exit 1 ;;
esac

base=$(git rev-parse --verify "${base}^{commit}")
tip=$(git rev-parse --verify "${tip}^{commit}")
printf '[Full GitHub comparison](%s/compare/%s...%s)\n\n' "$repo" "$base" "$tip" >> "$scratch/header"

safety=$OUT_DIR/safety.md
safety_report "$base..$tip" "$repo" > "$safety"
"${mode}_footer" > "$scratch/footer"
# Reserve the blank separator and room for the omission count from limited_list.
commit_budget() {
    echo $((59999 - 64 - $(wc -c < "$safety") - $(wc -c < "$scratch/header") - $(wc -c < "$scratch/footer")))
}
budget=$(commit_budget)
if (( budget < 0 )); then
    # The body already overflows with the plain commit list removed.
    budget=0
    safety_report "$base..$tip" "$repo" 2000 > "$safety"
    if (( $(commit_budget) < 0 )); then
        path_bytes=4000
        "${mode}_footer" > "$scratch/footer"
    fi
fi
{
    cat "$safety"
    echo
    cat "$scratch/header"
    limited_list "$commits" 1e30 "$budget" ""
    cat "$scratch/footer"
} > "$scratch/body"
if (( $(wc -c < "$scratch/body") >= 60000 )); then
    echo 'Sync body exceeds the publication limit' >&2
    exit 1
fi
cat "$scratch/body"
