fn main() {
    arm64_entropy_probe::probe().expect("OS entropy probe failed");
    let result = std::thread::spawn(|| 20 + 22)
        .join()
        .expect("worker panicked");
    assert_eq!(result, 42);
    println!("QNX_PORTS_OK backends=2 thread=42");
}
