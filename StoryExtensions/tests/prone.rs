#[macro_export] macro_rules! log { ($($x:tt)*) => { eprintln!($($x)*) } }
mod prone {
    pub fn from_settings(get:&dyn Fn(&str)->Option<String>) {
        assert_eq!(get("key_prone").as_deref(), Some("5a"));
        assert_eq!(get("pad_prone").as_deref(), Some("1"));
        assert_eq!(get("prone_weapons").as_deref(), Some("1"));
    }
}
#[path="../src/up40/vise-plugin/src/settings.rs"] mod settings;
#[path="../src/up40/vise-plugin/src/foreign.rs"] mod foreign;
#[test] fn keyboard_z(){
    let v=settings::load(std::path::Path::new("src/up40/prone-firing.ini"));
    assert_eq!(v,settings::Cfg{key:b'Z' as u16,..Default::default()});
    settings::apply(&v);
}

