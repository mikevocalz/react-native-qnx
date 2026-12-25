#include "VisionCamera.hpp"

#include "VisionCameraQnxErrors.hpp"

namespace margelo::nitro::camera {

using qnx::backendUnavailable;

PermissionStatus VisionCamera::getCameraPermissionStatus() {
  throw backendUnavailable("cameraPermissionStatus");
}
PermissionStatus VisionCamera::getMicrophonePermissionStatus() {
  throw backendUnavailable("microphonePermissionStatus");
}
bool VisionCamera::getSupportsMultiCamSessions() {
  throw backendUnavailable("supportsMultiCamSessions");
}

Promise<bool> VisionCamera::requestCameraPermission() {
  return Promise<bool>::rejected(std::make_exception_ptr(backendUnavailable("requestCameraPermission")));
}
Promise<bool> VisionCamera::requestMicrophonePermission() {
  return Promise<bool>::rejected(std::make_exception_ptr(backendUnavailable("requestMicrophonePermission")));
}
Promise<std::shared_ptr<HybridCameraSessionSpec>> VisionCamera::createCameraSession(bool) {
  return Promise<std::shared_ptr<HybridCameraSessionSpec>>::rejected(std::make_exception_ptr(backendUnavailable("createCameraSession")));
}
Promise<std::shared_ptr<HybridCameraSessionConfigSpec>> VisionCamera::resolveConstraints(
    const std::shared_ptr<HybridCameraDeviceSpec>&, const std::vector<CameraOutputConfiguration>&,
    const std::vector<std::variant<FPSConstraint, VideoStabilizationModeConstraint,
                                   PreviewStabilizationModeConstraint, ResolutionBiasConstraint,
                                   VideoDynamicRangeConstraint, PhotoHDRConstraint,
                                   PixelFormatConstraint, BinnedConstraint>>&,
    const std::optional<bool>&) {
  return Promise<std::shared_ptr<HybridCameraSessionConfigSpec>>::rejected(std::make_exception_ptr(backendUnavailable("resolveConstraints")));
}
Promise<std::shared_ptr<HybridCameraDeviceFactorySpec>> VisionCamera::createDeviceFactory() {
  return Promise<std::shared_ptr<HybridCameraDeviceFactorySpec>>::rejected(std::make_exception_ptr(backendUnavailable("createDeviceFactory")));
}
std::shared_ptr<HybridCameraPhotoOutputSpec> VisionCamera::createPhotoOutput(const PhotoOutputOptions&) {
  throw backendUnavailable("createPhotoOutput");
}
std::shared_ptr<HybridCameraVideoOutputSpec> VisionCamera::createVideoOutput(const VideoOutputOptions&) {
  throw backendUnavailable("createVideoOutput");
}
std::shared_ptr<HybridCameraFrameOutputSpec> VisionCamera::createFrameOutput(const FrameOutputOptions&) {
  throw backendUnavailable("createFrameOutput");
}
std::shared_ptr<HybridCameraDepthFrameOutputSpec> VisionCamera::createDepthFrameOutput(
    const DepthFrameOutputOptions&) {
  throw backendUnavailable("createDepthFrameOutput");
}
std::shared_ptr<HybridCameraPreviewOutputSpec> VisionCamera::createPreviewOutput() {
  throw backendUnavailable("createPreviewOutput");
}
std::shared_ptr<HybridCameraObjectOutputSpec> VisionCamera::createObjectOutput(const ObjectOutputOptions&) {
  throw backendUnavailable("createObjectOutput");
}
std::shared_ptr<HybridCameraOutputSynchronizerSpec> VisionCamera::createOutputSynchronizer(
    const std::vector<std::shared_ptr<HybridCameraOutputSpec>>&) {
  throw backendUnavailable("createOutputSynchronizer");
}
std::shared_ptr<HybridZoomGestureControllerSpec> VisionCamera::createZoomGestureController() {
  throw backendUnavailable("createZoomGestureController");
}
std::shared_ptr<HybridTapToFocusGestureControllerSpec> VisionCamera::createTapToFocusGestureController() {
  throw backendUnavailable("createTapToFocusGestureController");
}
std::shared_ptr<HybridOrientationManagerSpec> VisionCamera::createOrientationManager(OrientationSource) {
  throw backendUnavailable("createOrientationManager");
}
std::shared_ptr<HybridFrameRendererSpec> VisionCamera::createFrameRenderer() {
  throw backendUnavailable("createFrameRenderer");
}
std::shared_ptr<HybridMeteringPointSpec> VisionCamera::createNormalizedMeteringPoint(
    double, double, const std::optional<double>&) {
  throw backendUnavailable("createNormalizedMeteringPoint");
}

} // namespace margelo::nitro::camera
