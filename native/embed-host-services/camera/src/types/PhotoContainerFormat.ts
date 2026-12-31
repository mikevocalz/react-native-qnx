// SPDX-License-Identifier: MIT
/** The file format of a stored photo. */
export type PhotoContainerFormat = 'jpeg' | 'heic' | 'dng' | 'tiff' | 'dcm' | 'unknown';
/** The file format a photo output is asked for. */
export type TargetPhotoContainerFormat = 'jpeg' | 'heic' | 'dng' | 'native';
