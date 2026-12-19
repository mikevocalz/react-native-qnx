#pragma once

// The GUI half of the Nitro documents API: DocumentServices over a
// QtDocuments. Every service call copies its arguments into a task on the GUI
// thread through `gui` and returns, from the JavaScript thread or the GUI
// thread alike. Events go to the receiver set through `connect`, on the GUI
// thread; the Nitro adapter posts them to JavaScript.
//
// `documents` and `gui` must outlive every JavaScript host that uses the
// services: declare them before the host, as the playground does.

#include "QnxDocumentServices.hpp"
#include "QtDocuments.h"

#include <memory>

namespace rnqnx::runtime {
class QueuedCallTarget;
}

namespace rnqnx::documents {

std::shared_ptr<nitro::DocumentServices> makeDocumentServices(QtDocuments& documents,
                                                              runtime::QueuedCallTarget& gui);

}  // namespace rnqnx::documents
