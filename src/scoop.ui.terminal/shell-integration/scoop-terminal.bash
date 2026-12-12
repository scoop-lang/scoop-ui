# Source from an interactive Bash startup file.
[[ $- == *i* && ${TERM_PROGRAM-} == scoop-terminal && -z ${__scoop_integration-} ]] || return 0
__scoop_has_ps0=0
if (( BASH_VERSINFO[0] > 4 || (BASH_VERSINFO[0] == 4 && BASH_VERSINFO[1] >= 4) )); then
    __scoop_has_ps0=1
elif [[ -n $(trap -p DEBUG) ]]; then
    # Older Bash has one DEBUG slot. Leave the existing hook in control.
    return 0
fi
__scoop_integration=1
__scoop_seen=
__scoop_ready=
__scoop_ran=

__scoop_report_directory() {
    local LC_ALL=C text=$PWD host=${HOSTNAME:-localhost} encoded='' c hex i
    case $host in *[!a-zA-Z0-9.:-]*) host=localhost ;; esac
    for ((i=0; i<${#text}; i++)); do
        c=${text:i:1}
        case $c in
            [a-zA-Z0-9/._~-]) encoded+=$c ;;
            *) printf -v hex '%02X' "'$c"; encoded+=%${hex: -2} ;;
        esac
    done
    printf '\033]7;file://%s%s\007' "$host" "$encoded"
}

__scoop_prompt_begin() {
    __scoop_status=$?
    __scoop_ready=
    if [[ -n $__scoop_seen && ( $__scoop_has_ps0 == 1 || -n $__scoop_ran ) ]]; then
        printf '\033]133;D;%d\007' "$__scoop_status"
    fi
    __scoop_ran=
    __scoop_seen=1
    __scoop_report_directory
    return "$__scoop_status"
}

__scoop_prompt_end() {
    local begin='\[\e]133;A\a\]' end='\[\e]133;B\a\]'
    [[ $PS1 == "$begin"* ]] || PS1=$begin$PS1$end
    __scoop_ready=1
    return "$__scoop_status"
}

if (( __scoop_has_ps0 )); then
    PS0=$'\e]133;C\a'${PS0-}
else
    __scoop_preexec() {
        if [[ -n $__scoop_ready && $BASH_COMMAND != __scoop_prompt_begin ]]; then
            __scoop_ready=
            __scoop_ran=1
            printf '\033]133;C\007'
        fi
    }
    trap '__scoop_preexec' DEBUG
fi

if [[ $(declare -p PROMPT_COMMAND 2>/dev/null) == 'declare -a '* ]]; then
    PROMPT_COMMAND=(__scoop_prompt_begin "${PROMPT_COMMAND[@]}" __scoop_prompt_end)
else
    PROMPT_COMMAND="__scoop_prompt_begin"$'\n'"${PROMPT_COMMAND-}"$'\n'"__scoop_prompt_end"
fi
