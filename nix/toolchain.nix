# The BA2 GCC toolchain, built from the sources pinned in sources.json.
#
# The consumer passes its pinned vendor BA2 toolchain, which supplies the
# assembler, the JN51xx C library and the ABI reference for check-abi.py.
# The build runs tools/build-toolchain.sh unchanged, including its ABI, C++
# and LTO checks; the vendor binutils archive is fetched here so the build
# itself never downloads.
{ pkgs, vendorToolchain }:
let
  sources = builtins.fromJSON (builtins.readFile ../sources.json);
  gccSource = pkgs.fetchurl {
    url = sources.gcc.url;
    sha256 = sources.gcc.sha256;
  };
  binutilsArchive = pkgs.fetchurl {
    url = sources.binutils_origin.url;
    sha256 = sources.binutils_origin.sha256;
  };
in
pkgs.stdenv.mkDerivation {
  pname = "ba2-gcc";
  version = sources.gcc.version;
  src = pkgs.lib.cleanSourceWith {
    src = ../.;
    filter = path: type: !(pkgs.lib.hasSuffix "/.git" path);
  };
  nativeBuildInputs = with pkgs; [
    python3 gnumake gmp mpfr libmpc zlib flex bison texinfo perl patch xz which file binutils
  ];
  # GCC 16's own libcpp trips the wrapper's format hardening (see README).
  hardeningDisable = [ "format" ];
  dontConfigure = true;
  dontInstall = true;
  dontStrip = true;
  buildPhase = ''
    runHook preBuild
    export HOME="$TMPDIR"
    work="$TMPDIR/ba2-gcc"
    mkdir -p "$work/sources" "$work/build/linker-sources"
    tar -xf ${gccSource} -C "$work/sources"
    cp ${binutilsArchive} "$work/build/linker-sources/${sources.binutils_origin.archive}"
    chmod u+w "$work/build/linker-sources/${sources.binutils_origin.archive}"
    export BA2_BUILD_JOBS="$NIX_BUILD_CORES"
    bash tools/build-toolchain.sh "$work/sources/gcc-${sources.gcc.version}" \
        "$work/build" "$out" ${vendorToolchain}
    runHook postBuild
  '';
}
