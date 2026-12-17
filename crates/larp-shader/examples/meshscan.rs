// Local diagnostic: every mesh program's group and output shape.
use std::io::Read;
fn main() {
    let args: Vec<String> = std::env::args().collect();
    let mut data = Vec::new();
    std::fs::File::open(&args[1]).unwrap().read_to_end(&mut data).unwrap();
    let mut pos = 8;
    while pos + 4 <= data.len() {
        let n = u32::from_le_bytes(data[pos..pos + 4].try_into().unwrap()) as usize;
        pos += 4;
        if pos + n > data.len() { break; }
        let c = &data[pos..pos + n];
        pos += n;
        let h = blake3::hash(c).to_hex()[..16].to_owned();
        let Ok(cont) = larp_shader::Container::parse(c) else { continue };
        for part in &cont.parts {
            if part.fourcc != larp_shader::FourCC::DXIL { continue; }
            let Ok(progs) = larp_shader::native_programs(part.data) else { continue };
            for p in progs {
                if let larp_shader::native::StageIo::Ms(m) = &p.io {
                    let prim = m.outputs.iter().filter(|o| o.param & 0x80 != 0).count();
                    println!("{h} w64={} thr={} mv={} mp={} vout={} pout={} lds={} clip={:#x} vgprs={}", p.wave64, m.threads, m.max_vertices, m.max_primitives, m.outputs.len() - prim, prim, m.lds_bytes, m.clip_cntl, p.vgprs);
                }
            }
        }
    }
}
