'use strict';

// Runtime twin of WindowSizeClass.d.ts, so the deep import that file declares resolves.
const { getWindowSizeClass } = require('./layout');

function useWindowSizeClass() {
  return getWindowSizeClass(require('react-native').useWindowDimensions());
}

module.exports = { getWindowSizeClass, useWindowSizeClass };
