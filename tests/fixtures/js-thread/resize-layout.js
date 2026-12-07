// Consume the same title-bar inset and Fabric layout event an application uses.
// The child fills the content area below the overlay, so a resize changes its
// native bounds even if the JavaScript event is lost.
const fabric = globalThis.nativeFabricUIManager;
const inset = globalThis.__RNQNX_TITLE_BAR_INSET__;
const target = {};
globalThis.layoutInsetEvents = 0;
globalThis.__rctDeviceEventEmitter = {
  emit(name) {
    if (name === 'rnqnxTitleBarInsetDidChange') {
      globalThis.layoutInsetEvents++;
      const { top, right, bottom, left } = globalThis.__RNQNX_TITLE_BAR_INSET__;
      globalThis.lastInset = [top, right, bottom, left].join(',');
    }
  },
};
fabric.registerEventHandler((instance, type, payload) => {
  if (instance === target && type === 'topLayout') {
    const { x, y, width, height } = payload.layout;
    globalThis.lastLayout = [x, y, width, height].join(',');
  }
});
const child = fabric.createNode(
  651,
  'View',
  11,
  {
    position: 'absolute',
    top: inset ? inset.top : 0,
    left: 0,
    right: 0,
    bottom: 0,
    onLayout: true,
    collapsable: false,
  },
  target
);
const children = fabric.createChildSet();
fabric.appendChildToSet(children, child);
fabric.completeRoot(11, children);
