#![allow(dead_code)]

pub mod heroic {
    pub mod overlay {
        pub mod common {
            include!(concat!(env!("OUT_DIR"), "/heroic.overlay.common.rs"));
        }

        pub mod content {
            include!(concat!(env!("OUT_DIR"), "/heroic.overlay.content.rs"));
        }

        pub mod render {
            include!(concat!(env!("OUT_DIR"), "/heroic.overlay.render.rs"));
        }
    }
}
