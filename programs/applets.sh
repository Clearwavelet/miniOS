# miniOS BusyBox applet survey.
#
# Installed into the ramfs as "applets.sh" and run as `sh applets.sh`.
# It runs from a FILE, not from the console, so the shell never blocks on
# stdin and the whole sweep finishes in one boot.
#
# Protocol: p <name> <command...> prints
#     @@BEGIN <name>
#     <whatever the command prints>
#     @@RC <name> <exit code>
# "feature-*" blocks print @@BEGIN ... @@END because they need shell syntax
# that cannot be passed through "$@".
# A probe with @@BEGIN but no @@RC hung or killed the shell - that is how a
# stall shows up in the log.  tools/applet_survey.py turns this into a table.
#
# Deliberate exclusions (probed separately, because they never terminate):
#   yes              - infinite output
#   read             - blocks on stdin
#   cat/head/tail    - with no file argument they also read stdin

p() {
	name="$1"
	shift
	echo "@@BEGIN $name"
	"$@"
	echo "@@RC $name $?"
}

echo "@@SURVEY applets.sh v1"

# ---- coreutils-ish applets ----
p basename-file basename /a/b/c.txt
p basename-dir basename /a/b/
p cat-file cat readme.txt
p cat-number cat -n readme.txt
p cat-missing cat nosuchfile.txt
p date-plain date
p date-utc date -u
p date-rfc date -R
p dirname-file dirname /a/b/c.txt
p echo-plain echo a b c
p echo-nonewline echo -n "nonl>"
p echo-escape echo -e "tab>\t<tab"
p env-dump env
p false-cmd false
p head-default head readme.txt
p head-two head -n 2 readme.txt
p head-bytes head -c 5 readme.txt
p kill-list kill -l
p kill-nosuch kill -TERM 999
p ls-plain ls
p ls-long ls -l
p ls-all ls -a
p ls-one-column ls -1
p ls-one-file ls readme.txt
p ls-missing ls nosuchfile.txt
p mkdir-dir mkdir surveydir
p ls-newdir ls surveydir
p printenv-dump printenv
p printenv-one printenv PATH
p pwd-cmd pwd
p touch-file touch touchtest.txt
p ls-touched ls touchtest.txt
p rm-file rm touchtest.txt
p ls-after-rm ls touchtest.txt
p rm-recursive rm -r surveydir
p seq-count seq 3
p seq-step seq 1 2 7
p shell-c sh -c "echo nested-sh"
p shell-c-status sh -c "exit 7"
p sleep-one sleep 1
p tail-two tail -n 2 readme.txt
p tail-bytes tail -c 8 readme.txt
p test-file test -f readme.txt
p bracket-true [ 1 = 1 ]
p bracket-false [ 1 = 2 ]
p test-arith [ 1 -lt 2 ]
p true-cmd true
p uname-plain uname
p uname-all uname -a
p uname-release uname -r
p wc-lines wc -l readme.txt
p wc-bytes wc -c readme.txt
p wc-words wc -w readme.txt
p which-found which ls
p which-missing which nosuchcmd

# ---- shell builtins ----
p builtin-type type ls
p builtin-cd cd /
p builtin-umask umask
p builtin-alias alias
p builtin-export export
p builtin-jobs jobs
p help-builtin help

# ---- parser / language features ----
echo "@@BEGIN feature-variable"
surveyvar=hello
echo "variable:$surveyvar"
echo "@@END feature-variable"

echo "@@BEGIN feature-arithmetic"
echo "arithmetic:$((6 * 7))"
echo "@@END feature-arithmetic"

echo "@@BEGIN feature-for"
for survey_i in a b c; do echo "for:$survey_i"; done
echo "@@END feature-for"

echo "@@BEGIN feature-while"
survey_n=0
while [ "$survey_n" -lt 3 ]; do echo "while:$survey_n"; survey_n=$((survey_n + 1)); done
echo "@@END feature-while"

echo "@@BEGIN feature-if"
if [ 1 -eq 1 ]; then echo "if:then-taken"; else echo "if:else-taken"; fi
echo "@@END feature-if"

echo "@@BEGIN feature-case"
case b in
	a) echo "case:a-branch" ;;
	b) echo "case:b-branch" ;;
	*) echo "case:default-branch" ;;
esac
echo "@@END feature-case"

echo "@@BEGIN feature-function"
survey_fn() { echo "function:called"; }
survey_fn
echo "@@END feature-function"

echo "@@BEGIN feature-glob"
echo *
echo "@@END feature-glob"

echo "@@BEGIN feature-alias"
alias survey_alias="echo aliased-command"
survey_alias
echo "@@END feature-alias"

echo "@@BEGIN feature-logical-and"
true && echo "logical:and-ok"
echo "@@END feature-logical-and"

echo "@@BEGIN feature-logical-or"
false || echo "logical:or-ok"
echo "@@END feature-logical-or"

echo "@@BEGIN feature-printf-builtin"
printf "printf:%d %s\n" 42 str
echo "@@END feature-printf-builtin"

echo "@@BEGIN feature-command-substitution"
echo "substitution:[$(echo inner-command)]"
echo "@@END feature-command-substitution"

echo "@@BEGIN feature-pipeline"
echo "pipeline-payload" | cat
echo "@@END feature-pipeline"

echo "@@BEGIN feature-redirect-write"
echo "written-by-redirect" > redirecttest.txt
echo "@@RC feature-redirect-write $?"
echo "@@END feature-redirect-write"

p redirect-read-back cat redirecttest.txt
p redirect-verify ls redirecttest.txt

echo "@@BEGIN feature-background"
sleep 1 &
echo "background:started"
wait
echo "@@END feature-background"

echo "@@SURVEY-END"
