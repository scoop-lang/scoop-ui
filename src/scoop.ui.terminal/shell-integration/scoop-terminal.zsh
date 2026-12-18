# Source from an interactive Zsh startup file.
[[ -o interactive && ${TERM_PROGRAM-} == scoop-terminal && -z ${__scoop_integration-} ]] || return 0
typeset -g __scoop_integration=1 __scoop_ran=''

__scoop_report_directory() {
    emulate -L zsh
    local LC_ALL=C text=$PWD host=${HOST:-localhost} encoded='' c hex
    local -i i
    [[ $host != *[^a-zA-Z0-9.:-]* ]] || host=localhost
    for ((i=1; i<=${#text}; i++)); do
        c=$text[i]
        case $c in
            [a-zA-Z0-9/._~-]) encoded+=$c ;;
            *) printf -v hex '%%%02X' "'$c"; encoded+=$hex ;;
        esac
    done
    printf '\033]7;file://%s%s\007' "$host" "$encoded"
}

__scoop_prompt_begin() {
    local last=$?
    if [[ -n $__scoop_ran ]]; then
        printf '\033]133;D;%d\007' "$last"
        __scoop_ran=''
    fi
    __scoop_report_directory
    return "$last"
}

__scoop_prompt_end() {
    local begin=$'%{\e]133;A\a%}' end=$'%{\e]133;B\a%}'
    [[ $PROMPT == "$begin"* ]] || PROMPT=$begin$PROMPT$end
}

__scoop_preexec() {
    __scoop_ran=1
    printf '\033]133;C\007'
}

typeset -ga precmd_functions preexec_functions
precmd_functions=(__scoop_prompt_begin "${precmd_functions[@]}" __scoop_prompt_end)
preexec_functions+=(__scoop_preexec)
