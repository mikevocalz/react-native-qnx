// Nested-modal input probe for the physical Pi 400 run. Two stacked React
// Native Modals over a counting background. rnqnx-inject drives Tab,
// Shift+Tab, Escape, wheel and pointer; the app logs lifecycle and focus
// events so the run log proves which surface received input.
const React = require('react');
const AppRegistry = require('react-native').AppRegistry;
const View = require('react-native').View;
const Text = require('react-native').Text;
const Modal = require('react-native').Modal;
const Pressable = require('react-native').Pressable;
const TextInput = require('react-native').TextInput;
const ScrollView = require('react-native').ScrollView;

const h = React.createElement;
const log = (m) => console.log('NESTEDMODAL ' + m);
const fb = (id) => ({
  onFocus: () => log('focus ' + id),
  onBlur: () => log('blur ' + id),
});

function Field({ label, testID, onFocus, onBlur }) {
  return h(
    View,
    { style: { marginVertical: 8 } },
    h(Text, { style: { color: '#9fb4c8', fontSize: 13 } }, label),
    h(TextInput, {
      testID,
      onFocus: () => {
        log('focus ' + testID);
        onFocus && onFocus();
      },
      onBlur: () => {
        log('blur ' + testID);
        onBlur && onBlur();
      },
      style: {
        borderWidth: 1,
        borderColor: '#2fb5a8',
        color: '#ffffff',
        padding: 10,
        fontSize: 16,
      },
      placeholder: 'type here',
      placeholderTextColor: '#5a6b7d',
    })
  );
}

function ModalCard({ title, children, onClose }) {
  return h(
    View,
    {
      style: {
        width: '86%',
        maxWidth: 520,
        padding: 24,
        backgroundColor: '#16222e',
        borderRadius: 14,
      },
    },
    h(
      Text,
      { style: { color: '#ffffff', fontSize: 20, fontWeight: '600', marginBottom: 12 } },
      title
    ),
    children,
    h(
      Pressable,
      {
        ...fb('close-' + title),
        onPress: () => {
          log('press close-' + title);
          onClose();
        },
        style: {
          marginTop: 16,
          padding: 12,
          backgroundColor: '#2fb5a8',
          borderRadius: 8,
          alignItems: 'center',
        },
      },
      h(Text, { style: { color: '#0b1219', fontWeight: '700' } }, 'Close ' + title)
    )
  );
}

function NestedModalApp() {
  const [outer, setOuter] = React.useState(false);
  const [inner, setInner] = React.useState(false);
  // Nothing increments this yet: the label shows 0 on every run.
  const [presses] = React.useState(0);
  React.useEffect(() => {
    log('app mounted');
  }, []);
  return h(
    View,
    {
      style: {
        flex: 1,
        backgroundColor: '#0b1219',
        alignItems: 'center',
        justifyContent: 'center',
      },
    },
    h(Text, { style: { color: '#9fb4c8', marginBottom: 8 } }, 'Nested modal probe'),
    h(
      Text,
      { style: { color: '#ffffff', fontSize: 24, marginBottom: 20 } },
      'background presses: ' + presses
    ),
    h(
      Pressable,
      {
        testID: 'open-outer',
        ...fb('open-outer'),
        onPress: () => {
          log('press open-outer');
          setOuter(true);
        },
        style: { padding: 14, paddingHorizontal: 28, backgroundColor: '#33507a', borderRadius: 8 },
      },
      h(Text, { style: { color: '#ffffff', fontWeight: '700' } }, 'Open outer modal')
    ),
    h(
      Modal,
      {
        visible: outer,
        transparent: true,
        onRequestClose: () => {
          log('outer onRequestClose');
          setInner(false);
          setOuter(false);
        },
      },
      h(
        View,
        {
          style: {
            flex: 1,
            alignItems: 'center',
            justifyContent: 'center',
            backgroundColor: 'rgba(0,0,0,0.6)',
          },
        },
        h(
          ModalCard,
          {
            title: 'outer',
            onClose: () => {
              log('outer close');
              setOuter(false);
            },
          },
          h(Field, { label: 'outer field', testID: 'outer-field' }),
          h(
            Pressable,
            {
              testID: 'open-inner',
              ...fb('open-inner'),
              onPress: () => {
                log('press open-inner');
                setInner(true);
              },
              style: {
                marginTop: 8,
                padding: 12,
                backgroundColor: '#7a5a33',
                borderRadius: 8,
                alignItems: 'center',
              },
            },
            h(Text, { style: { color: '#ffffff', fontWeight: '700' } }, 'Open inner modal')
          ),
          h(
            Pressable,
            {
              disabled: true,
              style: {
                marginTop: 8,
                padding: 12,
                backgroundColor: '#333a44',
                borderRadius: 8,
                alignItems: 'center',
              },
            },
            h(Text, { style: { color: '#77808c' } }, 'Disabled control (outer)')
          ),
          h(
            ScrollView,
            {
              style: { marginTop: 10, height: 90, borderWidth: 1, borderColor: '#33507a' },
              onScroll: (e) => log('outer-scroll y=' + Math.round(e.nativeEvent.contentOffset.y)),
              scrollEventThrottle: 100,
            },
            ...Array.from({ length: 12 }, (_, i) =>
              h(
                Text,
                { key: i, style: { color: '#9fb4c8', padding: 6 } },
                'outer scroll row ' + (i + 1)
              )
            )
          ),
          h(
            Modal,
            {
              visible: inner,
              transparent: true,
              onRequestClose: () => {
                log('inner onRequestClose');
                setInner(false);
              },
            },
            h(
              View,
              {
                style: {
                  flex: 1,
                  alignItems: 'center',
                  justifyContent: 'center',
                  backgroundColor: 'rgba(0,0,0,0.7)',
                },
              },
              h(
                ModalCard,
                {
                  title: 'inner',
                  onClose: () => {
                    log('inner close');
                    setInner(false);
                  },
                },
                h(Field, { label: 'inner field', testID: 'inner-field' }),
                h(
                  Pressable,
                  {
                    disabled: true,
                    style: {
                      marginTop: 8,
                      padding: 12,
                      backgroundColor: '#333a44',
                      borderRadius: 8,
                      alignItems: 'center',
                    },
                  },
                  h(Text, { style: { color: '#77808c' } }, 'Disabled control (inner)')
                ),
                h(
                  ScrollView,
                  {
                    style: { marginTop: 10, height: 80, borderWidth: 1, borderColor: '#7a5a33' },
                    onScroll: (e) =>
                      log('inner-scroll y=' + Math.round(e.nativeEvent.contentOffset.y)),
                    scrollEventThrottle: 100,
                  },
                  ...Array.from({ length: 10 }, (_, i) =>
                    h(
                      Text,
                      { key: i, style: { color: '#9fb4c8', padding: 6 } },
                      'inner scroll row ' + (i + 1)
                    )
                  )
                )
              )
            )
          )
        )
      )
    )
  );
}

AppRegistry.registerComponent('RNQnxPlayground', () => NestedModalApp);
module.exports = NestedModalApp;
