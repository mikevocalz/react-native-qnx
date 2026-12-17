/**
 * `RefreshControl` for QNX.
 *
 * QNX has no native pull view. The QNX ScrollView detects the pull itself
 * (Libraries/Components/ScrollView/PullToRefresh.js) from this element's
 * `onRefresh`, `refreshing` and `enabled` props, and mounts this element at the
 * top of its content. While `refreshing` is true it draws a Qt Quick spinner
 * (ActivityIndicator) with the optional iOS `title`; otherwise it draws
 * nothing and takes no space.
 *
 * Colors: `tintColor` (iOS) wins, then the first of `colors` (Android), else
 * the ActivityIndicator default. `progressBackgroundColor` fills the row.
 * `size` 'large' maps to the large spinner. `progressViewOffset` moves the row
 * down by that many points.
 */

'use strict';

const React = require('react');
const ActivityIndicator =
  require('react-native/Libraries/Components/ActivityIndicator/ActivityIndicator').default;
const View = require('react-native/Libraries/Components/View/View').default;
const Text = require('react-native/Libraries/Text/Text').default;

const h = React.createElement;

function RefreshControl(props) {
  if (props.refreshing !== true) {
    return null;
  }
  const color =
    props.tintColor != null
      ? props.tintColor
      : Array.isArray(props.colors) && props.colors.length > 0
        ? props.colors[0]
        : undefined;
  return h(
    View,
    {
      testID: props.testID,
      accessibilityRole: 'progressbar',
      accessibilityLabel: props.title || 'Refreshing',
      style: [
        styles.row,
        props.progressBackgroundColor != null && {
          backgroundColor: props.progressBackgroundColor,
        },
        typeof props.progressViewOffset === 'number' && { marginTop: props.progressViewOffset },
      ],
    },
    h(ActivityIndicator, {
      animating: true,
      color,
      size: props.size === 'large' ? 'large' : 'small',
    }),
    props.title
      ? h(
          Text,
          { style: [styles.title, props.titleColor != null && { color: props.titleColor }] },
          props.title
        )
      : null
  );
}

RefreshControl.defaultProps = {
  refreshing: false,
};

const styles = {
  row: {
    alignItems: 'center',
    justifyContent: 'center',
    paddingVertical: 12,
  },
  title: {
    marginTop: 6,
    fontSize: 13,
  },
};

module.exports = RefreshControl;
module.exports.default = RefreshControl;
