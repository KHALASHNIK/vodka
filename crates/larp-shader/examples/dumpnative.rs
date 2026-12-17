// Local diagnostic: print a console program's root layout, used resources and SP3 code.
use std::io::Read;
fn main() {
    let args: Vec<String> = std::env::args().collect();
    let mut data = Vec::new();
    std::fs::File::open(&args[1]).unwrap().read_to_end(&mut data).unwrap();
    let want: Vec<&str> = args[2..].iter().map(String::as_str).collect();
    let mut pos = 8;
    while pos + 4 <= data.len() {
        let n = u32::from_le_bytes(data[pos..pos + 4].try_into().unwrap()) as usize;
        pos += 4;
        if pos + n > data.len() { break; }
        let c = &data[pos..pos + n];
        pos += n;
        let h = blake3::hash(c).to_hex()[..16].to_owned();
        if !want.contains(&h.as_str()) { continue; }
        println!("==== {h}");
        match larp_shader::emit::translate(c) {
            Ok(t) => { if let Ok(dir) = std::env::var("DXIL_OUT") { std::fs::write(format!("{dir}/{h}.dxil"), &t.dxil).unwrap(); } println!("translated: stage {:?} root_cbvs {:?} root_srvs {:?} root_uavs {:?} indexed {:?} user_data {} dxil {}", t.stage, t.root_cbvs, t.root_srvs, t.root_uavs, t.root_indexed_views, t.user_data.len(), t.dxil.len()) },
            Err(e) => println!("translate error {e}"),
        }
        if std::env::var_os("NOCODE").is_some() { continue; }
        let Ok(cont) = larp_shader::Container::parse(c) else { println!("no container"); continue };
        for part in &cont.parts {
            if part.fourcc != larp_shader::FourCC::DXIL { continue; }
            match larp_shader::native_programs(part.data) {
                Ok(progs) => for p in progs {
                    println!("stage {:?} wave64 {} vgprs {}", p.stage, p.wave64, p.vgprs);
                    for l in &p.layout { println!("  root {:?}", l); }
                    for u in &p.used { println!("  used {:?}", u); }
                    match larp_shader::gfx10::decode(&p.code) {
                        Ok(insts) => for i in insts { println!("    {:05x} {}", i.offset, i.text(p.wave64)); },
                        Err(e) => println!("  decode error {e}"),
                    }
                },
                Err(e) => println!("native error {e}"),
            }
        }
    }
}
