#!/usr/bin/env bash
# Self-test for .claude/hooks/guard-git.sh: blocked and allowed commands.
set -uo pipefail
guard="$(git rev-parse --show-toplevel)/.claude/hooks/guard-git.sh"
failures=0

check() {
    local expected="$1" cmd="$2" code
    jq -n --arg c "$cmd" '{tool_name:"Bash",tool_input:{command:$c}}' | "$guard" >/dev/null 2>&1
    code=$?
    if [[ "$expected" == block && $code -ne 2 ]] || [[ "$expected" == allow && $code -ne 0 ]]; then
        echo "FAIL ($expected, exit $code): $cmd"
        failures=$((failures + 1))
    fi
}

check block 'git commit --no-verify -m x'
check block 'git commit --no-ver -m x'
check block 'git commit -anm x'
check block 'git commit -n -m x'
check block 'cd ui && git commit -nm "x"'
check block 'bash -c "git commit -n -m x"'
check block 'LEFTHOOK=0 git commit -m x'
check block 'export LEFTHOOK=0; git commit -m x'
check block 'SKIP=ui-lint git commit -m x'
check block 'git -c core.hooksPath=/dev/null commit -m x'
check block 'git -C . -c core.hooksPath=/dev/null commit -m x'
check block 'git config core.hooksPath /tmp'
check block 'GIT_CONFIG_GLOBAL=/tmp/x git commit -m x'
check block 'rm .git/hooks/pre-commit'
check block 'lefthook uninstall'
check block 'git push --no-verify origin x'
check block 'git config --global user.email x@y.z'
check block 'git config user.email someone@example.com'
check block 'gh auth switch -u jeanmarc5592'
check block 'GH_TOKEN=$(gh auth token -u jeanmarc5592) gh pr ready 3'
check block 'gh pr merge 3 --squash'
check block 'gh pr create --title x --body y'
check block 'gh api graphql -f query="mutation { markPullRequestReadyForReview(input:{}) { clientMutationId } }"'
check block 'gh api -X PUT repos/o/r/pulls/3/merge'
check block 'gh api --method PATCH repos/o/r/pulls/3 -f draft=false'
check block 'echo "" > lefthook.yml'
check block 'sed -i "" "s/x/y/" .clang-tidy'
check block 'rm docs/PROCESS.md'
check block 'cat x | tee ui/eslint.config.js'
check block 'git checkout -- .claude/settings.json'

check allow 'git commit -m "feat: add -n flag to cli"'
check allow 'git commit -m "fix: handle n samples"'
check allow 'git status'
check allow 'git config user.email'
check allow 'git push -u origin chore/m0-foundation'
check allow 'GH_TOKEN=$(gh auth token -u jeanmarc5592) gh pr create --draft --title x --body y'
check allow 'gh pr view 3'
check allow 'gh api repos/o/r/pulls/3'
check allow 'cat lefthook.yml'
check allow 'grep -n hook docs/PROCESS.md'
check allow 'cmake --build build/debug'
check allow 'pnpm --dir ui test'

if [[ $failures -gt 0 ]]; then
    echo "$failures guard check(s) failed"
    exit 1
fi
echo "all guard checks passed"
