# Sourced from the repository root by dev and run.
: "${JANK:?run inside nix develop}"
: "${WX_CONFIG:?run inside nix develop}"

# jank does not track transitive includes when reusing compiled modules.
mkdir -p target
if [[ ! -f target/.native.hpp ]] || ! cmp -s src/cljn_wxwidgets/native.hpp target/.native.hpp; then
  rm -rf target/_cache
  cp -f src/cljn_wxwidgets/native.hpp target/.native.hpp
fi

# wx-config emits separate lines for compiler and linker flags. jank takes
# separate arguments for -I, -D and -L and doesn't accept -pthread.
# On macOS (wxOSX) wx-config also emits "-framework X", which jank spells
# "--framework X".
wx_output=$("$WX_CONFIG" --cxxflags --libs adv,core,base)
read -r -a wx_words <<< "${wx_output//$'\n'/ }"
flags=(-I src -I test --module-path src:examples:examples/7guis:test)
for word in "${wx_words[@]}"; do
  case $word in
    -pthread) ;;
    -framework) flags+=(--framework) ;;
    -I*|-D*|-L*) flags+=("${word:0:2}" "${word:2}") ;;
    *) flags+=("$word") ;;
  esac
done
