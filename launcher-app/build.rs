fn main() {
    // The version shown in the UI is the release version (e.g. `1.4.0`, `ttxm1.4.0`),
    // injected by build.ps1 / package.ps1 via MEGURI_APP_VERSION. Cargo.toml's
    // version is only the crate's own number and is not bumped per release.
    println!("cargo:rerun-if-env-changed=MEGURI_APP_VERSION");
    let version = std::env::var("MEGURI_APP_VERSION")
        .ok()
        .filter(|v| !v.trim().is_empty())
        .unwrap_or_else(|| std::env::var("CARGO_PKG_VERSION").unwrap_or_default());
    println!("cargo:rustc-env=MEGURI_APP_VERSION={version}");

    // Build scripts are compiled for the host, so pick the resource step from the target env.
    if std::env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("windows") {
        println!("cargo:rerun-if-changed=assets/meguri-icon.ico");
        let mut resource = winresource::WindowsResource::new();
        resource.set_icon("assets/meguri-icon.ico");
        resource.set("ProductName", "Petit Planet Meguri");
        resource.set("FileDescription", "Petit Planet Meguri launcher");
        resource.set("InternalName", "Meguri");
        resource.set("OriginalFilename", "Meguri.exe");
        resource.set("ProductVersion", &version);
        resource.set("FileVersion", &version);
        if let Err(error) = resource.compile() {
            println!("cargo:warning=could not embed the Windows icon: {error}");
        }
    }
}
