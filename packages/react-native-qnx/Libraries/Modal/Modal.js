/**
 * QNX copy of React Native 0.88.1's Libraries/Modal/Modal.js.
 *
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 * Licensed under the MIT license found in the LICENSE file in the root directory
 * of the react-native source tree.
 *
 * Upstream calls `onDismiss` only on iOS, where the native view stays mounted
 * until its dismiss animation ends and then reports it. On qnx the modal has no
 * close animation: the native view is removed in the same commit that sets
 * `visible` to false, so this copy calls `onDismiss` from componentDidUpdate
 * once that commit has happened. `onShow` comes from the host
 * (QtModalBridge, when the modal enters the window).
 *
 * How this file was made: upstream's file with Flow types and comments removed
 * (Babel, @babel/plugin-transform-flow-strip-types over the Hermes parser), then
 * formatted. Every functional difference is marked `QNX`: the imports (spelled
 * `react-native/Libraries/...`, because a copy outside React Native's tree
 * cannot use its relative paths or `@react-native/virtualized-lists`) and the `onDismiss` lines in
 * componentDidUpdate. tests/js/override-paths-match-upstream.test.mjs pins the
 * React Native version this copy belongs to.
 */

// QNX: imports spelled from react-native/Libraries.
import RCTModalHostView from 'react-native/Libraries/Modal/RCTModalHostViewNativeComponent';
// QNX: the package is not resolvable from outside React Native's tree; this
// react-native file re-exports the same resetter.
import { VirtualizedListContextResetter } from 'react-native/Libraries/Lists/VirtualizedListContext';
import * as React from 'react';
const ScrollView = require('react-native/Libraries/Components/ScrollView/ScrollView').default;
const View = require('react-native/Libraries/Components/View/View').default;
const AppContainer = require('react-native/Libraries/ReactNative/AppContainer').default;
const I18nManager = require('react-native/Libraries/ReactNative/I18nManager').default;
const { RootTagContext } = require('react-native/Libraries/ReactNative/RootTag');
const StyleSheet = require('react-native/Libraries/StyleSheet/StyleSheet').default;
const Platform = require('react-native/Libraries/Utilities/Platform').default;
let uniqueModalIdentifier = 0;
function confirmProps(props) {
  if (__DEV__) {
    if (
      props.presentationStyle &&
      props.presentationStyle !== 'overFullScreen' &&
      props.transparent === true
    ) {
      console.warn(
        `Modal with '${props.presentationStyle}' presentation style and 'transparent' value is not supported.`
      );
    }
    if (props.navigationBarTranslucent === true && props.statusBarTranslucent !== true) {
      console.warn(
        'Modal with translucent navigation bar and without translucent status bar is not supported.'
      );
    }
    if (Platform.OS === 'ios' && props.allowSwipeDismissal === true && !props.onRequestClose) {
      console.warn(
        'Modal requires the onRequestClose prop when used with `allowSwipeDismissal`. This is necessary to prevent state corruption.'
      );
    }
  }
}
class Modal extends React.Component {
  static defaultProps = {
    visible: true,
    hardwareAccelerated: false,
  };
  static contextType = RootTagContext;
  constructor(props) {
    super(props);
    if (__DEV__) {
      confirmProps(props);
    }
    this._identifier = uniqueModalIdentifier++;
    this.state = {
      isRendered: props.visible === true,
    };
  }
  componentWillUnmount() {
    if (Platform.OS === 'ios') {
      this.setState({
        isRendered: false,
      });
    }
  }
  componentDidUpdate(prevProps) {
    if (prevProps.visible === false && this.props.visible === true) {
      this.setState({
        isRendered: true,
      });
    }
    // QNX: the native modal left the window in the commit that hid it.
    if (
      Platform.OS === 'qnx' &&
      prevProps.visible === true &&
      this.props.visible !== true &&
      this.props.onDismiss
    ) {
      this.props.onDismiss();
    }
    if (__DEV__) {
      confirmProps(this.props);
    }
  }
  _shouldShowModal() {
    if (Platform.OS === 'ios') {
      return this.props.visible === true || this.state.isRendered === true;
    }
    return this.props.visible === true;
  }
  render() {
    if (!this._shouldShowModal()) {
      return null;
    }
    const containerStyles = {};
    if (this.props.transparent === true) {
      containerStyles.backgroundColor = 'transparent';
    } else if (this.props.backdropColor != null) {
      containerStyles.backgroundColor = this.props.backdropColor;
    }
    let animationType = this.props.animationType || 'none';
    let presentationStyle = this.props.presentationStyle;
    if (!presentationStyle) {
      presentationStyle = 'fullScreen';
      if (this.props.transparent === true) {
        presentationStyle = 'overFullScreen';
      }
    }
    const innerChildren = __DEV__ ? (
      <AppContainer rootTag={this.context}>{this.props.children}</AppContainer>
    ) : (
      this.props.children
    );
    const onDismiss = () => {
      if (Platform.OS === 'ios') {
        this.setState(
          {
            isRendered: false,
          },
          () => {
            if (this.props.onDismiss) {
              this.props.onDismiss();
            }
          }
        );
      }
    };
    return (
      <RCTModalHostView
        animationType={animationType}
        presentationStyle={presentationStyle}
        transparent={this.props.transparent}
        hardwareAccelerated={this.props.hardwareAccelerated}
        onRequestClose={this.props.onRequestClose}
        onShow={this.props.onShow}
        onDismiss={onDismiss}
        ref={this.props.modalRef}
        visible={this.props.visible}
        statusBarTranslucent={this.props.statusBarTranslucent}
        navigationBarTranslucent={this.props.navigationBarTranslucent}
        identifier={this._identifier}
        style={styles.modal}
        onStartShouldSetResponder={this._shouldSetResponder}
        supportedOrientations={this.props.supportedOrientations}
        onOrientationChange={this.props.onOrientationChange}
        allowSwipeDismissal={this.props.allowSwipeDismissal}
        testID={this.props.testID}
      >
        <VirtualizedListContextResetter>
          <ScrollView.Context.Provider value={null}>
            <View style={[styles.container, this.props.style, containerStyles]} collapsable={false}>
              {innerChildren}
            </View>
          </ScrollView.Context.Provider>
        </VirtualizedListContextResetter>
      </RCTModalHostView>
    );
  }
  _shouldSetResponder() {
    return true;
  }
}
const side = I18nManager.getConstants().isRTL ? 'right' : 'left';
const styles = StyleSheet.create({
  modal: {
    position: 'absolute',
  },
  container: {
    [side]: 0,
    top: 0,
    flex: 1,
    backgroundColor: 'white',
  },
});
function Wrapper({ ref, ...props }) {
  return <Modal {...props} modalRef={ref} />;
}
Wrapper.displayName = 'Modal';
Wrapper.Context = VirtualizedListContextResetter;
export default Wrapper;
