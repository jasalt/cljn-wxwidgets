# Sourced from the repository root by dev and run.
: "${JANK:?run inside nix develop}"
: "${WX_CONFIG:?run inside nix develop}"

# wx-config emits separate lines for compiler and linker flags. jank takes
# separate arguments for -I, -D and -L and doesn't accept -pthread.
wx_output=$("$WX_CONFIG" --cxxflags --libs core,base)
read -r -a wx_words <<< "${wx_output//$'\n'/ }"
flags=(-I src --module-path src:examples:examples/7guis:test)
for word in "${wx_words[@]}"; do
  case $word in
    -pthread) ;;
    -I*|-D*|-L*) flags+=("${word:0:2}" "${word:2}") ;;
    *) flags+=("$word") ;;
  esac
done
