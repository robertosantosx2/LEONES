//! Minimal CLI for validating and inspecting an orbital store.
#![forbid(unsafe_code)]

use std::env;
use std::process::ExitCode;
use sgf_store::OrbitalStore;

fn run() -> Result<(), Box<dyn std::error::Error>> {
    let mut args = env::args().skip(1);
    match args.next().as_deref() {
        Some("inspect") => {
            let path = args.next().ok_or("usage: sgf inspect <store-path>")?;
            let mut store = OrbitalStore::open(path)?;
            let records = store.read_all()?;
            let bytes: usize = records.iter().map(|record| record.payload.len()).sum();
            println!("records={} payload_bytes={}", records.len(), bytes);
            for record in records {
                println!("id={} session={} range=[{}, {}) fidelity={:?} payload_bytes={}",
                    record.id, record.session.as_str(), record.range.start().get(),
                    record.range.end().get(), record.fidelity, record.payload.len());
            }
        }
        _ => return Err("usage: sgf inspect <store-path>".into()),
    }
    Ok(())
}

fn main() -> ExitCode {
    match run() {
        Ok(()) => ExitCode::SUCCESS,
        Err(error) => { eprintln!("sgf: {error}"); ExitCode::FAILURE }
    }
}
