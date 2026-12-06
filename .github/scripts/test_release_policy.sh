#!/usr/bin/env bash
set -euo pipefail

validator=$(realpath "$(dirname "$0")/validate_release.sh")
upload_workflow=$(realpath "$(dirname "$0")/../workflows/upload.yml")
publisher=$(realpath "$(dirname "$0")/publish_release.sh")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"

git init -q
git -c user.name=Tester -c user.email=release@example.invalid commit --allow-empty -qm main
git update-ref refs/remotes/origin/main HEAD
GITHUB_SHA=$(git rev-parse HEAD)
export GITHUB_SHA
export GITHUB_EVENT_NAME=push GITHUB_REF_NAME=v1.2.3 GITHUB_REF=refs/tags/v1.2.3 GITHUB_REPOSITORY=test/test
export GITHUB_EVENT_PATH="$tmp/event.json" RUNNER_TEMP="$tmp"
printf '{"deleted":false}\n' > "$GITHUB_EVENT_PATH"
git -c tag.gpgSign=false tag v1.2.3

gh() {
  local arg response paginate=false slurp=false
  case "$*" in
    *deployment-branch-policies*) response=$POLICIES ;;
    *'/releases?'*) response=$RELEASES ;;
    *'/environments/production') printf '%s\n' "$ENVIRONMENT"; return ;;
    'api --method POST repos/test/test/releases/generate-notes -f tag_name=v3.4.1.1 -f configuration_file_path=.github/release.yml --jq .body')
      [[ $# == 10 ]] || return 2
      [[ "${NOTES_ERROR:-false}" != true ]] || { printf 'Notes API unavailable\n' >&2; return 1; }
      printf '%s\n' '## Other changes' '' '* Example pull request'
      return
      ;;
    "release create v3.4.1.1 dist/mrubyc-esp32_3.4.1.1.tgz --verify-tag --notes-file $RUNNER_TEMP/release-notes.md")
      [[ $# == 7 && -f $4 && -f $7 ]] || return 2
      printf '%s\n' 'Release command verified'
      return
      ;;
    *) return 1 ;;
  esac
  for arg in "$@"; do
    case "$arg" in
      --paginate) paginate=true ;;
      --slurp) slurp=true ;;
    esac
  done
  if [[ "$paginate" == true && "$slurp" == true ]]; then
    printf '%s\n' "$response"
  else
    jq -c '.[0]' <<< "$response"
  fi
}
export -f gh
export ENVIRONMENT='{"can_admins_bypass":false,"deployment_branch_policy":{"protected_branches":false,"custom_branch_policies":true},"protection_rules":[{"type":"required_reviewers","reviewers":[{}]}]}'
export POLICIES='[{"branch_policies":[{"type":"tag","name":"v*"}]}]'
export RELEASES='[[]]'

reject() {
  local message=$1 output
  shift
  if output=$("$@" 2>&1) || [[ "$output" != *"$message"* ]]; then
    printf 'Expected rejection: %s\n%s\n' "$message" "$output" >&2
    exit 1
  fi
}

bash "$validator"
git -c tag.gpgSign=false -c user.name=Tester -c user.email=release@example.invalid tag -a v1.2.4 -m test
GITHUB_REF_NAME=v1.2.4 GITHUB_REF=refs/tags/v1.2.4 bash "$validator"
git update-ref refs/tags/v1.2.5 refs/tags/v1.2.4
GITHUB_REF_NAME=v1.2.5 GITHUB_REF=refs/tags/v1.2.5 reject 'Annotated tag name does not match' bash "$validator"
GITHUB_REF_NAME=v1.2.4 reject 'Tag name does not match' bash "$validator"
GITHUB_EVENT_PATH=/dev/null reject 'non-deletion tag push' bash "$validator"
printf '{"deleted":true}\n' > "$GITHUB_EVENT_PATH"
reject 'non-deletion tag push' bash "$validator"
printf '{"deleted":false}\n' > "$GITHUB_EVENT_PATH"
git -c user.name=Tester -c user.email=release@example.invalid commit --allow-empty -qm off-main
reject 'push event, and checkout' bash "$validator"
git -c tag.gpgSign=false tag v1.2.6
GITHUB_REF_NAME=v1.2.6 GITHUB_REF=refs/tags/v1.2.6 GITHUB_SHA="$(git rev-parse HEAD)" \
  reject 'in main history' bash "$validator"
ENVIRONMENT="$(jq -c '.can_admins_bypass = true' <<< "$ENVIRONMENT")" \
  reject 'disallow administrator bypass' bash "$validator" --publish-check
ENVIRONMENT="$(jq -c '.protection_rules = []' <<< "$ENVIRONMENT")" \
  reject 'require reviewers' bash "$validator" --publish-check
POLICIES='[{"branch_policies":[{"type":"tag","name":"v*"}]},{"branch_policies":[{"type":"branch","name":"main"}]}]' \
  reject 'only the v* tag policy' bash "$validator" --publish-check
POLICIES='null' reject 'only the v* tag policy' bash "$validator" --publish-check
bash "$validator" --publish-check
RELEASES='[[],[{"tag_name":"v1.2.3","draft":false}]]' \
  reject 'no existing Release' bash "$validator" --publish-check
RELEASES='[[{"tag_name":"v1.2.3","draft":true}]]' \
  reject 'no existing Release' bash "$validator" --publish-check
RELEASES='[[],[{"tag_name":"v1.2.3","draft":true}]]' \
  reject 'no existing Release' bash "$validator" --publish-check
if ! sed -n '/^  production:$/,/^  release:$/p' "$upload_workflow" | grep -E '^      contents: write( |$)' >/dev/null; then
  printf 'The pre-Registry Release check needs contents: write to see drafts.\n' >&2
  exit 1
fi
RELEASES='[{"unexpected":[]}]' reject 'no existing Release' bash "$validator" --publish-check
printf 'Release policy tests passed.\n'

export GH_REPO=test/test
archive=mrubyc-esp32_3.4.1.1.tgz
mkdir dist
printf 'archive fixture' > dist/mrubyc-esp32_3.4.1~1.tgz
sha256=$(sha256sum dist/mrubyc-esp32_3.4.1~1.tgz)
sha256=${sha256%% *}
NOTES_ERROR=true reject 'Notes API unavailable' bash "$publisher" 3.4.1~1 v3.4.1.1 "$sha256"
output=$(bash "$publisher" 3.4.1~1 v3.4.1.1 "$sha256")
grep -Fxq 'Release command verified' <<< "$output"
printf '%s  %s\n' "$sha256" "dist/$archive" | sha256sum --check
notes="$RUNNER_TEMP/release-notes.md"
grep -Fxq 'idf.py add-dependency "openblink/mrubyc-esp32==3.4.1~1"' "$notes"
grep -Fq 'https://components.espressif.com/components/openblink/mrubyc-esp32/versions/3.4.1~1' "$notes"
grep -Fq 'https://github.com/test/test/blob/v3.4.1.1/README.md#requirements' "$notes"
grep -Fq "https://github.com/test/test/releases/download/v3.4.1.1/$archive" "$notes"
grep -Fq "'$sha256' '$archive' | sha256sum --check" "$notes"
grep -Fq "gh attestation verify '$archive'" "$notes"
grep -Fxq "  --source-ref 'refs/tags/v3.4.1.1'" "$notes"
sed -n '/^<summary>Full changelog<\/summary>$/,/^<\/details>$/p' "$notes" | grep -Fx '* Example pull request' >/dev/null
printf 'Release notes tests passed.\n'
