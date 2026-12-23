{
  description = "cljn-wxwidgets development shell";

  inputs = {
    # Upstream ClojureNative, pinned in flake.lock. To use a local checkout:
    # nix develop --override-input jank 'git+file:../clojurenative?submodules=1'
    jank.url = "git+https://github.com/clojurenative/clojurenative?ref=main&submodules=1";
    # wx must share ClojureNative's glibc, so take nixpkgs from ClojureNative.
    nixpkgs.follows = "jank/nixpkgs";
  };

  outputs = { self, nixpkgs, jank }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" "aarch64-darwin" "x86_64-darwin" ];
      forAllSystems = f: nixpkgs.lib.genAttrs systems f;
    in
    {
      devShells = forAllSystems (system:
        let
          pkgs = nixpkgs.legacyPackages.${system};
          lib = pkgs.lib;
          # https://github.com/clojurenative/clojurenative/issues/1276: with the
          # Darwin SDK's libc++, transitive includes bypass BDWGC's pthread_create
          # redirect, so `future` threads are unknown to the GC and abort.
          # Remove when that issue is fixed.
          jankPkg = jank.packages.${system}.default.overrideAttrs (_:
            pkgs.lib.optionalAttrs pkgs.stdenv.hostPlatform.isDarwin {
              NIX_CFLAGS_COMPILE = "-D_LIBCPP_REMOVE_TRANSITIVE_INCLUDES";
            });
          wx = pkgs.wxwidgets_3_2;
        in
        {
          default = pkgs.mkShell {
            packages = [ jankPkg wx pkgs.pkg-config ]
              ++ lib.optionals pkgs.stdenv.hostPlatform.isLinux [ pkgs.xvfb-run ];
            shellHook = ''
              export JANK="${jankPkg}/bin/jank"
              export WX_CONFIG="${wx}/bin/wx-config"
            '';
          };
        });
    };
}
