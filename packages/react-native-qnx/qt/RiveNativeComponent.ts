import type { CodegenTypes, HostComponent, ViewProps } from 'react-native';
import { codegenNativeComponent } from 'react-native';

type RiveError = Readonly<{ message: string }>;
type RiveReady = Readonly<{ scene: string }>;

interface NativeProps extends ViewProps {
  source: string;
  artboard?: string;
  animation?: string;
  stateMachine?: string;
  paused?: CodegenTypes.WithDefault<boolean, false>;
  inputsJson?: string;
  triggerName?: string;
  triggerSequence?: CodegenTypes.WithDefault<CodegenTypes.Int32, 0>;
  onRiveError?: CodegenTypes.DirectEventHandler<RiveError>;
  onRiveReady?: CodegenTypes.DirectEventHandler<RiveReady>;
}

export default codegenNativeComponent<NativeProps>('QnxRiveView') as HostComponent<NativeProps>;
