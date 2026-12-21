'use strict';

const { getWindowSizeClass, useWindowSizeClass } = require('./WindowSizeClass');
const { getGridLayout } = require('./GridLayout');
module.exports = {
  getWindowSizeClass,
  getGridLayout,
  useWindowSizeClass,
  get AdaptiveGrid() {
    return require('./AdaptiveGrid').AdaptiveGrid;
  },
  get AdaptiveShell() {
    return require('./AdaptiveShell').AdaptiveShell;
  },
  get defaultAdaptiveColors() {
    return require('./AdaptiveShell').defaultAdaptiveColors;
  },
};
