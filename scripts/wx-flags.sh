# Sourced from the repository root by dev and run.
module_path=src:examples:examples/7guis:test
if [[ ${MSYSTEM:-} == CLANG64 ]]; then
  : "${JANK:=$HOME/clojurenative/compiler+runtime/build/jank.exe}"
  : "${WX_CONFIG:=wx-config}"
  # The native Windows loader uses the JVM's semicolon separator.
  module_path=${module_path//:/;}
fi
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
flags=(-I src -I test --module-path "$module_path")
if [[ ${MSYSTEM:-} == CLANG64 ]]; then
  # jank resolves wx-config's -l names to static archives despite WXUSINGDLL.
  # Both the JIT and the linker can use the MSYS2 DLLs by basename instead.
  wx_prefix=$("$WX_CONFIG" --prefix)
  flags+=(-L "$wx_prefix/bin")
fi
for word in "${wx_words[@]}"; do
  case ${MSYSTEM:-}:$word in
    CLANG64:-lwx_mswu_core-3.2) word=-lwxmsw32u_core_gcc_custom ;;
    CLANG64:-lwx_baseu-3.2) word=-lwxbase32u_gcc_custom ;;
  esac
  case $word in
    -pthread) ;;
    -framework) flags+=(--framework) ;;
    -I*|-D*|-L*) flags+=("${word:0:2}" "${word:2}") ;;
    *) flags+=("$word") ;;
  esac
done
