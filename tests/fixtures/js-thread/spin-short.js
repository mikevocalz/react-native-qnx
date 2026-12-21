const t = Date.now();
while (Date.now() - t < 1500) {
  // Busy-wait: this fixture keeps the JS thread busy on purpose.
}
