//! Generates the C++ side of the cxx bridge and compiles it into the
//! Rust static library, so CMake only has to link a single Rust archive.
//!
//! If `SUDACHI_CXX_INCLUDE_DIR` is set (CMake does this), the generated
//! headers, and the C++ header they include, are copied there for the C++
//! wrapper to include.

use std::path::{Path, PathBuf};
use std::{env, fs, io};

const BRIDGE: &str = "src/ffi.rs";
/// C++ header used by the bridge (relative to the crate root).
const MEMORY_HEADER: &str = "include/memory.h";

fn main() {
    cxx_build::bridge(BRIDGE)
        .std("c++17")
        .compile("sudachi-cxx-bridge");

    println!("cargo:rerun-if-changed={BRIDGE}");
    println!("cargo:rerun-if-changed={MEMORY_HEADER}");
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-env-changed=SUDACHI_CXX_INCLUDE_DIR");

    if let Some(dest) = env::var_os("SUDACHI_CXX_INCLUDE_DIR") {
        let src = PathBuf::from(env::var_os("OUT_DIR").unwrap()).join("cxxbridge/include");
        let crate_dir = env::var("CARGO_PKG_NAME").unwrap();
        let manifest_dir = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap());
        let headers = [
            (src.join("rust/cxx.h"), "rust/cxx.h".to_owned()),
            (src.join(format!("{crate_dir}/{BRIDGE}.h")), format!("{crate_dir}/{BRIDGE}.h")),
            (manifest_dir.join(MEMORY_HEADER), format!("{crate_dir}/{MEMORY_HEADER}")),
        ];
        for (from, header) in headers {
            copy(&from, &Path::new(&dest).join(&header))
                .unwrap_or_else(|e| panic!("copying {header}: {e}"));
        }
    }
}

/// Copies `from` (following symlinks) to `to`, skipping unchanged files so
/// C++ sources are not rebuilt needlessly.
fn copy(from: &Path, to: &Path) -> io::Result<()> {
    let data = fs::read(from)?;
    if fs::read(to).ok().as_deref() == Some(data.as_slice()) {
        return Ok(());
    }
    fs::create_dir_all(to.parent().unwrap())?;
    fs::write(to, data)
}
