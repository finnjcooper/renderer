#include "Application.h"

int main() {
    static Application application;
    return application.run() ? 0 : 1;
}
