#include "LicenseManager.h"
static_assert(askp::LicenseManager{}.editingAllowed(), "Public host must always allow editing");
