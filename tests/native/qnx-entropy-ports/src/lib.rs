#![no_std]

/// Report only which backend failed. Never log the sample.
pub fn probe() -> Result<(), &'static str> {
    let mut bytes = [0u8; 32];
    gr3::fill(&mut bytes).map_err(|_| "getrandom 0.3.4 failed")?;
    gr4::fill(&mut bytes).map_err(|_| "getrandom 0.4.3 failed")
}

#[test]
fn both_backends_return_success() {
    probe().unwrap();
}
