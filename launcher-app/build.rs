fn main() {
    // Build scripts are compiled for the host, so pick the resource step from the target env.
    if std::env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("windows") {
        println!("cargo:rerun-if-changed=assets/meguri-icon.ico");
        let mut resource = winresource::WindowsResource::new();
        resource.set_icon("assets/meguri-icon.ico");
        resource.set("ProductName", "Petit Planet Meguri");
        resource.set("FileDescription", "Petit Planet Meguri launcher");
        resource.set("InternalName", "Meguri");
        resource.set("OriginalFilename", "Meguri.exe");
        if let Err(error) = resource.compile() {
            println!("cargo:warning=could not embed the Windows icon: {error}");
        }
    }
}
