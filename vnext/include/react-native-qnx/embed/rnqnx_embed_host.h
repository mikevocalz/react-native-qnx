/* SPDX-License-Identifier: MIT */
/*
 * Services the host process lends the apps librnqnx-embed draws for it: its
 * photo library, its camera, its hardware controls and its settings. The
 * library turns them into the Nitro objects the apps call
 * (marathon.MediaLibrary, marathon.PhotoEditor, marathon.MediaInput,
 * marathon.R1CameraStatus, camera.CameraFactory, marathon.ShellSettings,
 * marathon.WifiSettings, marathon.BluetoothSettings, marathon.CellularStatus,
 * marathon.CalendarStore).
 *
 * The host stays the only owner of the camera and the only writer of the
 * photo store. The library never opens either: every read, write and capture
 * is a call through this table, so a photo is stored by the same code whether
 * the host's own page or an app took it.
 *
 * Threads. Every function in the table is called on the Qt GUI thread, and
 * the host calls rnqnx_embed_host_event() and rnqnx_embed_input() on it too.
 * The library does pixel work (scaling, edits) on a worker of its own, on
 * buffers it copied; it does not call the table from that worker.
 *
 * Growth. The table starts with struct_size. A newer library reads only the
 * members an older host's struct_size covers and reports the rest as
 * unavailable. A NULL member means "this host cannot do that": the library
 * reports the matching capability as absent instead of failing a call.
 *
 * These symbols are additions to embed ABI 1 (rnqnx_embed.h): a host looks
 * them up with dlsym() and runs without them when the library is older.
 */
#ifndef RNQNX_EMBED_HOST_H
#define RNQNX_EMBED_HOST_H

#include "rnqnx_embed.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Results. 0 is success; failures are negative. */
enum {
  RNQNX_HOST_OK = 0,
  RNQNX_HOST_FAILED = -1,       /* The store or the camera refused; nothing changed. */
  RNQNX_HOST_MISSING = -2,      /* No photo with that id. */
  RNQNX_HOST_CORRUPT = -3,      /* The photo is stored but cannot be decoded. */
  RNQNX_HOST_FULL = -4,         /* No room for another photo. */
  RNQNX_HOST_BUSY = -5,         /* A capture is already running. */
  RNQNX_HOST_UNREACHABLE = -6,  /* The store, the camera or the service is not there at all. */
  RNQNX_HOST_NOT_SAVED = -7,    /* A setting was not saved; the old value still holds. */
  RNQNX_HOST_OUT_OF_RANGE = -8, /* A value outside its documented range; nothing changed. */
  RNQNX_HOST_RADIO_OFF = -9     /* The radio the command needs is off or absent. */
};

/* rnqnx_host_photo.flags */
enum {
  RNQNX_HOST_PHOTO_TRASHED = 1u << 0,
  RNQNX_HOST_PHOTO_FAVORITE = 1u << 1,
  RNQNX_HOST_PHOTO_SCREENSHOT = 1u << 2,
  RNQNX_HOST_PHOTO_FRONT = 1u << 3 /* Taken with the camera facing the user. */
};

/* One stored photo. Ids are the store's own and are never reused. */
typedef struct rnqnx_host_photo {
  uint64_t id;
  int64_t created_ms;       /* Unix time the photo was taken. */
  int64_t trash_expires_ms; /* When a trashed photo is erased; 0 when not trashed. */
  uint32_t width;
  uint32_t height;
  uint32_t bytes; /* Stored size. */
  uint32_t flags;
} rnqnx_host_photo;

/* photo_change operations */
enum {
  RNQNX_HOST_PHOTO_TRASH = 1,
  RNQNX_HOST_PHOTO_RESTORE = 2,
  RNQNX_HOST_PHOTO_ERASE = 3, /* For good. */
  RNQNX_HOST_PHOTO_FAVORITE_ON = 4,
  RNQNX_HOST_PHOTO_FAVORITE_OFF = 5
};

typedef struct rnqnx_host_capacity {
  uint64_t total_bytes;
  uint64_t free_bytes;
  uint64_t library_bytes;
  uint32_t photos_left; /* How many more photos fit. */
} rnqnx_host_capacity;

/* rnqnx_host_camera.state, in the order of the apps' R1CameraState. */
enum {
  RNQNX_HOST_CAMERA_READY = 0,
  RNQNX_HOST_CAMERA_BUSY = 1,
  RNQNX_HOST_CAMERA_TOO_HOT = 2,
  RNQNX_HOST_CAMERA_TOO_COLD = 3,
  RNQNX_HOST_CAMERA_QUARANTINED = 4,
  RNQNX_HOST_CAMERA_DISABLED = 5,
  RNQNX_HOST_CAMERA_UNAVAILABLE = 6
};

/* rnqnx_host_camera.facing */
enum {
  RNQNX_HOST_FACING_FRONT = 0,
  RNQNX_HOST_FACING_BACK = 1,
  RNQNX_HOST_FACING_PARKED = 2,
  RNQNX_HOST_FACING_UNKNOWN = 3
};

/* Why the last capture failed: rnqnx_host_camera.last_failure and the `b` of
 * RNQNX_HOST_EVENT_CAPTURED. In the order of the apps' R1CaptureFailure. */
enum {
  RNQNX_HOST_CAPTURE_NONE = 0,
  RNQNX_HOST_CAPTURE_INVALID = 1,
  RNQNX_HOST_CAPTURE_BUSY = 2,
  RNQNX_HOST_CAPTURE_SENSOR = 3,
  RNQNX_HOST_CAPTURE_RECEIVER = 4,
  RNQNX_HOST_CAPTURE_RESET = 5,
  RNQNX_HOST_CAPTURE_QUEUE = 6,
  RNQNX_HOST_CAPTURE_IRQ = 7,
  RNQNX_HOST_CAPTURE_TIMEOUT = 8,
  RNQNX_HOST_CAPTURE_SYNC = 9,
  RNQNX_HOST_CAPTURE_QUARANTINED = 10,
  RNQNX_HOST_CAPTURE_DISABLED = 11,
  RNQNX_HOST_CAPTURE_STORAGE_FULL = 12, /* The shot was taken and could not be stored. */
  RNQNX_HOST_CAPTURE_STORAGE = 13       /* The store refused the write. */
};

typedef struct rnqnx_host_camera {
  uint32_t state;
  uint32_t facing;
  uint32_t last_failure;
  uint32_t generation;         /* Raised each time the camera channel is rebuilt. */
  int32_t board_milli_celsius; /* INT32_MIN when the host has no reading. */
  uint32_t has_front;          /* 1 when the camera can face the user. */
  uint32_t has_back;
  uint32_t photo_width;        /* Size of a captured photo, upright. */
  uint32_t photo_height;
  uint32_t live_preview;       /* 1 when the host draws a live picture through camera_preview. */
} rnqnx_host_camera;

/* Receives pixels during the call that was given it. `rgba` is width x height
 * pixels of 4 bytes (R, G, B, A), rows `stride` bytes apart, upright, and is
 * valid only until the sink returns. */
typedef void (*rnqnx_host_pixels)(void* to, const uint8_t* rgba, uint32_t width, uint32_t height,
                                  uint32_t stride);

typedef struct rnqnx_embed_host {
  uint32_t struct_size; /* sizeof(rnqnx_embed_host) as the host compiled it. */
  void* context;        /* Passed back as the first argument of every member. */

  /* ---- Photo library ---- */

  /* Writes up to `capacity` photos, newest first, and returns how many the
   * store holds (trashed ones included), which may be more than `capacity`.
   * `out` may be NULL with capacity 0 to ask for the count. */
  uint32_t (*photos)(void* context, rnqnx_host_photo* out, uint32_t capacity);

  /* Trash, restore, erase or (un)favourite one photo. NULL-able per feature:
   * a host without favourites returns RNQNX_HOST_FAILED for 4 and 5 and sets
   * `features` below. */
  int (*photo_change)(void* context, uint64_t id, uint32_t operation);

  int (*capacity)(void* context, rnqnx_host_capacity* out);

  /* Writes the URL Qt Quick's Image loads for a photo into `url`
   * (NUL-terminated, at most url_len - 1 bytes): the full photo, or its
   * stored thumbnail when `thumbnail` is not 0. An image-provider URL
   * ("image://roll/12") or a file URL. Decoding happens in the host's
   * provider, off the GUI thread. */
  int (*photo_url)(void* context, uint64_t id, int thumbnail, char* url, size_t url_len);

  /* Decodes a photo for editing and hands the pixels to `sink` before
   * returning. `max_edge` asks for a copy whose longer side is at most that
   * many pixels (0 for full size); the host may hand over a larger one. */
  int (*photo_pixels)(void* context, uint64_t id, uint32_t max_edge, rnqnx_host_pixels sink,
                      void* to);

  /* Stores edited pixels as a new photo (the original is kept) and writes
   * its id to `id`. `quality` is JPEG quality, 1 to 100. The host encodes and
   * writes; RNQNX_HOST_FULL when there is no room. */
  int (*photo_add)(void* context, const uint8_t* rgba, uint32_t width, uint32_t height,
                   uint32_t stride, uint32_t quality, uint64_t* id);

  /* ---- Camera ---- */

  int (*camera)(void* context, rnqnx_host_camera* out);

  /* An app opened its camera screen (1) or left it (0). The host powers the
   * camera for as long as any app holds it open. */
  int (*camera_hold)(void* context, int open);

  /* Takes one photo facing the user (front 1) or away (0) and stores it.
   * Returns RNQNX_HOST_OK when the shot has started; the result arrives as
   * RNQNX_HOST_EVENT_CAPTURED carrying `token`. A failure return means no
   * shot was started and no event follows. */
  int (*camera_capture)(void* context, int front, uint64_t token);

  /* ---- What the host has ---- */

  /* RNQNX_HOST_FEATURE_* bits. */
  uint32_t features;

  /* ---- Settings ---- */

  /* Writes the state of one settings service (RNQNX_HOST_SETTINGS_*) into
   * `json` as one JSON object, UTF-8 and NUL-terminated, and returns its
   * length without the NUL. A return of json_len or more means it did not
   * fit and nothing useful was written: call again with a buffer one larger
   * than the return. RNQNX_HOST_UNREACHABLE when the host has no such
   * service. The members of each object are listed below. */
  int (*settings_read)(void* context, uint32_t service, char* json, size_t json_len);

  /* Runs one command (RNQNX_HOST_SETTINGS_COMMAND_*) on a service. `args` is
   * a JSON object, "{}" when the command takes none. It can hold a Wi-Fi
   * passphrase: neither side logs it or keeps it after the call. Returns
   * RNQNX_HOST_OK when the command was taken; what it did arrives as
   * RNQNX_HOST_EVENT_SETTINGS and the next settings_read. */
  int (*settings_call)(void* context, uint32_t service, uint32_t command, const char* args);

  /* ---- Live viewfinder ---- */

  /* Shows the host's live camera picture inside `parent_item` (the
   * QQuickItem* of the library's preview view; the host's own item fills it
   * and is deleted with it) and returns a handle for camera_preview_release,
   * or NULL when the host has no live picture. Frames go from the host's
   * camera into its own item: no pixels cross this table and no JavaScript
   * runs per frame. The picture moves only while an app holds the camera
   * (camera_hold) and is on screen; otherwise the host stops the stream. */
  void* (*camera_preview)(void* context, void* parent_item);
  void (*camera_preview_release)(void* context, void* preview);

  /* The side the app's camera session is configured for: front 1, back 0.
   * The live picture shows that side; camera() reports `facing` FRONT or
   * BACK once the lens has turned there. A shot still names its own side. */
  int (*camera_facing)(void* context, int front);
} rnqnx_embed_host;

/* settings_read and settings_call services, and the `a` of
 * RNQNX_HOST_EVENT_SETTINGS. */
enum {
  /* marathon.ShellSettings. {"clockFormat":"12h"|"24h", "brightnessStep":0-5
   * (absent without a backlight control), "volumePercent":0-100,
   * "isWheelReversed":bool, "lockDelay":"15-seconds"|"30-seconds"|"1-minute"|
   * "2-minutes"|"never", "isStoragePersistent":bool, "batteryMillivolts":n
   * (absent without a reading)} */
  RNQNX_HOST_SETTINGS_SHELL = 1,
  /* marathon.WifiSettings. {"isRadioOn":bool, "scan":"idle"|"scanning"|
   * "results"|"failed", "networks":[{"id":n, "name":"", "detail":"",
   * "isJoinable":bool, "isSecured":bool}], "connectedName":"" (absent when
   * not connected), "join":"idle"|"joining"|"joined"|"wrong-passphrase"|
   * "failed"}. connectedName is the SSID of the radio's current association,
   * worded as a network's "name" is, so the two compare equal. */
  RNQNX_HOST_SETTINGS_WIFI = 2,
  /* marathon.BluetoothSettings. {"isRadioOn":bool, "scan": as Wi-Fi,
   * "devices":[{"name":"", "detail":""}]} */
  RNQNX_HOST_SETTINGS_BLUETOOTH = 3,
  /* marathon.CellularStatus. {"isModemPresent":bool, "registration":"off"|
   * "starting"|"no-sim"|"sim-locked" (the SIM asks for a PIN or PUK, which
   * the host never sends)|"searching"|"registered"|"denied"|"paused" (the
   * radio is resting to save power)|"failed" (the modem stopped on an error),
   * "signalLevel":0-4, "operatorName":"" (absent when unknown)} */
  RNQNX_HOST_SETTINGS_CELLULAR = 4,
  /* marathon.CalendarStore. {"document":"" (the text the app last saved,
   * "" before its first save), "isStoragePersistent":bool, "shellEvents":
   * [{"date":"YYYY-MM-DD", "title":""}] (events saved by the shell's own
   * Calendar page, for the app to copy once), "imports":[{"id":n,
   * "origin":"browser"|"code", "name":"", "text":""}] (iCalendar files the
   * shell received for Calendar, oldest first, at most 4, each at most
   * 1048576 bytes, kept until the app takes them), "canScanCodes":bool} */
  RNQNX_HOST_SETTINGS_CALENDAR = 5
};

enum {
  /* Shell. args: any of clockFormat, brightnessStep, volumePercent,
   * isWheelReversed, lockDelay, as in the snapshot. Applies and saves them.
   * Calendar. args: either or both of "document":"" (at most 1048576 bytes
   * of UTF-8) and "reminders":[{"atMs":n, "title":"", "detail":""}] (at
   * most 64, titles and details at most 200 characters; they replace the
   * reminders the host raises). Saves both or neither.
   * RNQNX_HOST_NOT_SAVED, RNQNX_HOST_OUT_OF_RANGE. */
  RNQNX_HOST_SETTINGS_COMMAND_UPDATE = 1,
  /* Wi-Fi and Bluetooth. RNQNX_HOST_RADIO_OFF, RNQNX_HOST_BUSY.
   * Calendar. Opens the shell's code scanner; a calendar it reads arrives
   * in "imports". RNQNX_HOST_UNREACHABLE when canScanCodes is false. */
  RNQNX_HOST_SETTINGS_COMMAND_SCAN = 2,
  /* Wi-Fi and Bluetooth. Gives the radio back; the last results stay. */
  RNQNX_HOST_SETTINGS_COMMAND_SCAN_RELEASE = 3,
  /* Wi-Fi. args: {"networkId":n, "passphrase":""}. Progress arrives as
   * "join". RNQNX_HOST_RADIO_OFF, RNQNX_HOST_BUSY, RNQNX_HOST_MISSING for an
   * id that is not in the current scan. */
  RNQNX_HOST_SETTINGS_COMMAND_JOIN = 4,
  /* Wi-Fi. */
  RNQNX_HOST_SETTINGS_COMMAND_JOIN_CANCEL = 5,
  /* Calendar. args: {"importId":n}. Drops one entry of "imports" once the
   * app has read it. RNQNX_HOST_MISSING for an id that is not there. */
  RNQNX_HOST_SETTINGS_COMMAND_TAKE_IMPORT = 6
};

enum {
  RNQNX_HOST_FEATURE_WHEEL = 1u << 0,          /* A scroll wheel sends RNQNX_INPUT_WHEEL. */
  RNQNX_HOST_FEATURE_SHUTTER_BUTTON = 1u << 1, /* A hardware button sends RNQNX_INPUT_SHUTTER. */
  RNQNX_HOST_FEATURE_FAVORITES = 1u << 2,
  RNQNX_HOST_FEATURE_TRASH = 1u << 3,          /* Trash and restore; without it only erase. */
  RNQNX_HOST_FEATURE_R1 = 1u << 4              /* The host is a Rabbit R1 (R1CameraStatus.isR1). */
};

/*
 * Gives the library the host's services, or takes them away with NULL. The
 * library copies the table (up to the smaller of the two struct sizes); the
 * functions and `context` must stay valid until it is replaced or cleared.
 * Call it before rnqnx_embed_create(): an app reads what is available when it
 * starts. Returns 0, or -1 when struct_size is too small to hold `context`.
 */
RNQNX_EMBED_EXPORT int rnqnx_embed_set_host(const rnqnx_embed_host* host);

/* rnqnx_embed_host_event kinds */
enum {
  /* The library changed: a = RNQNX_HOST_CHANGE_*, b = the photo's id (0 for RESET). */
  RNQNX_HOST_EVENT_PHOTOS = 1,
  /* What camera() reports changed. */
  RNQNX_HOST_EVENT_CAMERA = 2,
  /* A capture finished: a = the token given to camera_capture, b = the new
   * photo's id, or minus an RNQNX_HOST_CAPTURE_* reason. */
  RNQNX_HOST_EVENT_CAPTURED = 3,
  /* What settings_read reports for a service changed: a = RNQNX_HOST_SETTINGS_*. */
  RNQNX_HOST_EVENT_SETTINGS = 4
};

enum {
  RNQNX_HOST_CHANGE_RESET = 0, /* Read everything again. */
  RNQNX_HOST_CHANGE_INSERTED = 1,
  RNQNX_HOST_CHANGE_UPDATED = 2,
  RNQNX_HOST_CHANGE_REMOVED = 3
};

/* The host reports a change to every mounted app. GUI thread. */
RNQNX_EMBED_EXPORT void rnqnx_embed_host_event(uint32_t kind, int64_t a, int64_t b);

/* rnqnx_embed_input kinds */
enum {
  RNQNX_INPUT_WHEEL = 1,       /* value = steps, signed. */
  RNQNX_INPUT_ACTION = 2,      /* The select control: "action". */
  RNQNX_INPUT_ACTION_LONG = 3, /* "action-long" */
  RNQNX_INPUT_FOCUS = 4,       /* "focus" */
  RNQNX_INPUT_SHUTTER = 5      /* "shutter" */
};

/*
 * Sends a hardware control to one app, the one on screen. Returns 1 when the
 * app has a listener for it (a MediaInput wheel or command listener) and it
 * was called, 0 when it has none and the host should do its own default (the
 * wheel scrolling the app's list, for example), and -1 for a NULL root or a
 * call off the GUI thread. Back is not sent here: see
 * rnqnx_embed_hardware_back().
 */
RNQNX_EMBED_EXPORT int rnqnx_embed_input(rnqnx_embed_root* root, uint32_t kind, int32_t value);

#ifdef __cplusplus
}
#endif

#endif /* RNQNX_EMBED_HOST_H */
