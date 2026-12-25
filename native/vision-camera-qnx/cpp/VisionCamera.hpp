#pragma once

#include <VisionCamera/HybridCameraFactorySpec.hpp>

namespace margelo::nitro::camera {

// The QNX `CameraFactory`. Until a camera source is linked, every member
// fails with `camera/backend-unavailable` instead of reporting a camera
// that does not exist.
class VisionCamera final : public HybridCameraFactorySpec {
 public:
  VisionCamera() = default;

  PermissionStatus getCameraPermissionStatus() override;
  PermissionStatus getMicrophonePermissionStatus() override;
  bool getSupportsMultiCamSessions() override;

  Promise<bool> requestCameraPermission() override;
  Promise<bool> requestMicrophonePermission() override;
  Promise<std::shared_ptr<HybridCameraSessionSpec>> createCameraSession(bool enableMultiCam) override;
  Promise<std::shared_ptr<HybridCameraSessionConfigSpec>> resolveConstraints(
      const std::shared_ptr<HybridCameraDeviceSpec>& device,
      const std::vector<CameraOutputConfiguration>& outputConfigurations,
      const std::vector<std::variant<FPSConstraint, VideoStabilizationModeConstraint,
                                     PreviewStabilizationModeConstraint, ResolutionBiasConstraint,
                                     VideoDynamicRangeConstraint, PhotoHDRConstraint,
                                     PixelFormatConstraint, BinnedConstraint>>& constraints,
      const std::optional<bool>& requiresMultiCam) override;
  Promise<std::shared_ptr<HybridCameraDeviceFactorySpec>> createDeviceFactory() override;
  std::shared_ptr<HybridCameraPhotoOutputSpec> createPhotoOutput(const PhotoOutputOptions& options) override;
  std::shared_ptr<HybridCameraVideoOutputSpec> createVideoOutput(const VideoOutputOptions& options) override;
  std::shared_ptr<HybridCameraFrameOutputSpec> createFrameOutput(const FrameOutputOptions& options) override;
  std::shared_ptr<HybridCameraDepthFrameOutputSpec> createDepthFrameOutput(
      const DepthFrameOutputOptions& options) override;
  std::shared_ptr<HybridCameraPreviewOutputSpec> createPreviewOutput() override;
  std::shared_ptr<HybridCameraObjectOutputSpec> createObjectOutput(const ObjectOutputOptions& options) override;
  std::shared_ptr<HybridCameraOutputSynchronizerSpec> createOutputSynchronizer(
      const std::vector<std::shared_ptr<HybridCameraOutputSpec>>& outputs) override;
  std::shared_ptr<HybridZoomGestureControllerSpec> createZoomGestureController() override;
  std::shared_ptr<HybridTapToFocusGestureControllerSpec> createTapToFocusGestureController() override;
  std::shared_ptr<HybridOrientationManagerSpec> createOrientationManager(
      OrientationSource orientationSource) override;
  std::shared_ptr<HybridFrameRendererSpec> createFrameRenderer() override;
  std::shared_ptr<HybridMeteringPointSpec> createNormalizedMeteringPoint(
      double x, double y, const std::optional<double>& size) override;
};

} // namespace margelo::nitro::camera
