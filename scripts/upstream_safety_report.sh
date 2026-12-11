#!/usr/bin/env bash
# Usage: upstream_safety_report.sh FROM..TO [https://github.com/OWNER/REPO]
# Single-quoted backticks in this script are literal Markdown.
# shellcheck disable=SC2016
set -euo pipefail

# Keep whole lines, count all omissions, and measure bytes conservatively for GitHub.
limited_list() {
    LC_ALL=C awk -v rows="$2" -v bytes="$3" -v more="$4" '
        NR <= rows && !cut && used + length($0) + 1 <= bytes {
            print; used += length($0) + 1; next
        }
        { cut++ }
        END { if (cut) printf "and %d more%s\n", cut, more }
    ' "$1"
}

review_item() {
    case $1 in
        heater) echo 'The temperature limits, the thermocouple-fault and over-temperature shutdown, and the PID output bounds still hold.' ;;
        pump-valve) echo "The pump gate timing and zero-cross qualification, and the valve's de-energised default, are unchanged or reviewed." ;;
        pressure) echo 'The pressure-scale handling (the 16 bar default ignored, 12 bar start), the 15 bar ceiling and sensor-fault cutoff still hold.' ;;
        switches) echo 'The switch debounce and the power-up state are unchanged or reviewed.' ;;
        protocol) echo 'The screen and the controller must update together. Check the `gaggimate.proto` field numbers and the defaults, and the handling of old and new peers.' ;;
        controller-core) echo 'Check task priorities, stack sizes, the watchdog feed and supervision, and the boot order.' ;;
        build) echo 'Check new or changed build flags, the board definitions and the library versions for the `controller-gaggiuino*` envs.' ;;
        port-only) echo 'Upstream should not touch this directory. Find out why.' ;;
        *) echo "Unknown safety category: $1" >&2; return 1 ;;
    esac
}

safety_report() (
    local range=$1 repo=${2%/} list_bytes=${3:-1e30}
    local paths scratch base tip category spec extra format more=''
    local -A specs=()
    local -a categories=() matched=() patterns=()
    paths=$(dirname -- "${BASH_SOURCE[0]}")/../.github/upstream-safety-paths
    paths=$(realpath -- "$paths")
    cd "$(git rev-parse --show-toplevel)"
    [[ $range == *..* && $range != *...* ]] || { echo 'Expected FROM..TO' >&2; exit 1; }
    base=$(git rev-parse --verify --end-of-options "${range%%..*}^{commit}")
    tip=$(git rev-parse --verify --end-of-options "${range#*..}^{commit}")
    range=$base..$tip
    scratch=$(mktemp -d)
    trap 'rm -rf -- "$scratch"' EXIT
    while read -r category spec extra || [[ -n $category ]]; do
        [[ -n $category && $category != '#'* ]] || continue
        review_item "$category" >/dev/null
        if [[ $spec != ':(glob)'?* || ( -n $extra && $extra != '#'* ) ]]; then
            echo "Invalid safety path for $category: $spec $extra" >&2
            exit 1
        fi
        if [[ ! -v specs[$category] ]]; then categories+=("$category"); fi
        specs[$category]+="$spec"$'\n'
    done < "$paths"
    (( ${#categories[@]} )) || { echo 'Empty safety path list' >&2; exit 1; }

    format='- %h %s'
    repo=${repo%/commit}
    if [[ -n $repo ]]; then
        format="- [%h]($repo/commit/%H) %s"
        more=" ([full comparison]($repo/compare/$base...$tip))"
    fi
    for category in "${categories[@]}"; do
        mapfile -t patterns <<< "${specs[$category]%$'\n'}"
        git log --full-history --no-merges --format="$format" "$range" -- "${patterns[@]}" > "$scratch/commits"
        [[ -s $scratch/commits ]] || continue
        matched+=("$category")
        git log --full-history --no-merges --no-renames --format= --name-only "$range" -- "${patterns[@]}" |
            sed '/^$/d' | LC_ALL=C sort -u | sed 's/^/- `/;s/$/`/' > "$scratch/files"
        {
            printf '\n### %s\n\nFiles\n\n' "$category"
            limited_list "$scratch/files" 50 "$list_bytes" "$more"
            printf '\nCommits\n\n'
            limited_list "$scratch/commits" 30 "$list_bytes" "$more"
        } >> "$scratch/sections"
    done
    if (( ! ${#matched[@]} )); then
        echo 'No upstream commit touches the watched paths. The machine test is still required (#23).'
        echo '<!-- safety: no -->'
        exit 0
    fi
    {
        echo '## Safety-relevant upstream changes'
        cat "$scratch/sections"
        cat <<'CHECKLIST'

### Review checklist

- [ ] Every write to a mains output (boiler SSR PA15, pump triac gate PA1, solenoid PC13) still goes through `coffee::Guard` with the fault-latch and per-actuator generation checks. No new direct pin writes.
- [ ] No blocking call on a control path: no `Serial.write`, waiting mutex or `delay` inside a `Guard`.
- [ ] Safe-off, the output interlock, the supervisor and IWDG behaviour are unchanged, or the change is understood and intended.
- [ ] Gaggiuino behaviour stays behind `ARDUINO_ARCH_STM32` or in Gaggiuino-specific files. The ESP32 path matches upstream.
- [ ] No new hardware assumption (pins, polarity, timing, calibration) without proof or an `// UNVERIFIED:` comment.
- [ ] Machine test on this branch before merge: one shot and one steam (#23).
CHECKLIST
        for category in "${matched[@]}"; do
            printf '%s' '- [ ] '
            review_item "$category"
        done
        printf '\n<!-- safety: yes -->\n'
    } > "$scratch/report"
    cat "$scratch/report"
)

if [[ ${BASH_SOURCE[0]} == "$0" ]]; then
    if (( $# < 1 || $# > 2 )); then
        echo 'Usage: upstream_safety_report.sh FROM..TO [REPOSITORY_URL]' >&2
        exit 1
    fi
    safety_report "$1" "${2:-}"
fi
