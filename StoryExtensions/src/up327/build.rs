fn main() {
    cc::Build::new().file("src/guard.c").compile("sl_guard");
    println!("cargo:rerun-if-changed=src/guard.c");
}
