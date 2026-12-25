// QNX body for the nitrogen adapter that lets VisionCamera pass a
// react-native-nitro-image `Image` across modules. nitro-image has no C++
// backend on QNX yet (its Qt backend is PR N12), so no Image object can exist
// here: converting one either way fails with `camera/image-unavailable`, and
// because fromNative() never returns, the member functions below are
// unreachable. N12 replaces this file with one that forwards to the C++
// HybridImageSpec.
#include <VisionCamera/HybridImageSpecCxx+NitroImage.hpp>

#include <VisionCamera/EncodedImageData.hpp>
#include <VisionCamera/RawPixelData.hpp>

#include "VisionCameraQnxErrors.hpp"

#include <exception>

namespace margelo::nitro::camera::adapters::NitroImage {

using qnx::imageUnavailable;

HybridImageSpecCxx HybridImageSpecCxx::fromNative(const std::shared_ptr<HybridObject>&) {
  throw imageUnavailable("Image");
}

double HybridImageSpecCxx::getWidth() const {
  throw imageUnavailable("Image.getWidth");
}

double HybridImageSpecCxx::getHeight() const {
  throw imageUnavailable("Image.getHeight");
}

RawPixelData HybridImageSpecCxx::toRawPixelData(const std::optional<bool>&) const {
  throw imageUnavailable("Image.toRawPixelData");
}

Promise<RawPixelData> HybridImageSpecCxx::toRawPixelDataAsync(const std::optional<bool>&) const {
  return Promise<RawPixelData>::rejected(std::make_exception_ptr(imageUnavailable("Image.toRawPixelDataAsync")));
}

EncodedImageData HybridImageSpecCxx::toEncodedImageData(ImageFormat, const std::optional<double>&) const {
  throw imageUnavailable("Image.toEncodedImageData");
}

Promise<EncodedImageData> HybridImageSpecCxx::toEncodedImageDataAsync(ImageFormat, const std::optional<double>&) const {
  return Promise<EncodedImageData>::rejected(std::make_exception_ptr(imageUnavailable("Image.toEncodedImageDataAsync")));
}

HybridImageSpecCxx HybridImageSpecCxx::resize(double, double) const {
  throw imageUnavailable("Image.resize");
}

Promise<HybridImageSpecCxx> HybridImageSpecCxx::resizeAsync(double, double) const {
  return Promise<HybridImageSpecCxx>::rejected(std::make_exception_ptr(imageUnavailable("Image.resizeAsync")));
}

HybridImageSpecCxx HybridImageSpecCxx::rotate(double, const std::optional<bool>&) const {
  throw imageUnavailable("Image.rotate");
}

Promise<HybridImageSpecCxx> HybridImageSpecCxx::rotateAsync(double, const std::optional<bool>&) const {
  return Promise<HybridImageSpecCxx>::rejected(std::make_exception_ptr(imageUnavailable("Image.rotateAsync")));
}

HybridImageSpecCxx HybridImageSpecCxx::crop(double, double, double, double) const {
  throw imageUnavailable("Image.crop");
}

Promise<HybridImageSpecCxx> HybridImageSpecCxx::cropAsync(double, double, double, double) const {
  return Promise<HybridImageSpecCxx>::rejected(std::make_exception_ptr(imageUnavailable("Image.cropAsync")));
}

HybridImageSpecCxx HybridImageSpecCxx::mirrorHorizontally() const {
  throw imageUnavailable("Image.mirrorHorizontally");
}

Promise<HybridImageSpecCxx> HybridImageSpecCxx::mirrorHorizontallyAsync() const {
  return Promise<HybridImageSpecCxx>::rejected(std::make_exception_ptr(imageUnavailable("Image.mirrorHorizontallyAsync")));
}

Promise<void> HybridImageSpecCxx::saveToFileAsync(const std::string&, ImageFormat, const std::optional<double>&) const {
  return Promise<void>::rejected(std::make_exception_ptr(imageUnavailable("Image.saveToFileAsync")));
}

Promise<std::string> HybridImageSpecCxx::saveToTemporaryFileAsync(ImageFormat, const std::optional<double>&) const {
  return Promise<std::string>::rejected(std::make_exception_ptr(imageUnavailable("Image.saveToTemporaryFileAsync")));
}

ArrayBuffer HybridImageSpecCxx::toThumbHash() const {
  throw imageUnavailable("Image.toThumbHash");
}

Promise<ArrayBuffer> HybridImageSpecCxx::toThumbHashAsync() const {
  return Promise<ArrayBuffer>::rejected(std::make_exception_ptr(imageUnavailable("Image.toThumbHashAsync")));
}

HybridImageSpecCxx HybridImageSpecCxx::renderInto(const HybridImageSpecCxx&, double, double, double, double) const {
  throw imageUnavailable("Image.renderInto");
}

Promise<HybridImageSpecCxx> HybridImageSpecCxx::renderIntoAsync(const HybridImageSpecCxx&, double, double, double, double) const {
  return Promise<HybridImageSpecCxx>::rejected(std::make_exception_ptr(imageUnavailable("Image.renderIntoAsync")));
}

} // namespace margelo::nitro::camera::adapters::NitroImage

namespace margelo::nitro {

using camera::adapters::NitroImage::HybridImageSpecCxx;

HybridImageSpecCxx JSIConverter<HybridImageSpecCxx>::fromJSI(jsi::Runtime&, const jsi::Value&) {
  throw camera::qnx::imageUnavailable("Image");
}

jsi::Value JSIConverter<HybridImageSpecCxx>::toJSI(jsi::Runtime&, const HybridImageSpecCxx&) {
  throw camera::qnx::imageUnavailable("Image");
}

bool JSIConverter<HybridImageSpecCxx>::canConvert(jsi::Runtime&, const jsi::Value&) {
  return false;
}

} // namespace margelo::nitro
