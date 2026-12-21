{
  description = "cljn-wxwidgets development shell";

  inputs = {
    # Project-specific ClojureNative worktree next to this checkout, on branch
    # llm-wxwidgets-support (origin/main plus fixes this library needs).
    # No ref: Nix builds whatever is committed in that worktree.
    # lfs=1: .github/img/banner.png is LFS-tracked; without it, fetches by rev
    # get the pointer file and the narHash differs from a worktree fetch.
    jank.url = "git+file:../clojurenative-wxwidgets?submodules=1&lfs=1";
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
          jankPkg = jank.packages.${system}.default;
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
