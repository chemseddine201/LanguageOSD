#include "app/app_state.hpp"

namespace languageosd {

AppState& App() {
    static AppState instance; // Construct-on-first-use idiom.
    return instance;
}

} // namespace languageosd
