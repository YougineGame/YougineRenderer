#include "Application.h"
#include <iostream>
#include <stdexcept>

// アプリケーションのエントリポイント。
// Applicationインスタンスを生成し、例外処理付きで実行する。
int main() {
    Application app;

    try {
        app.run();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
