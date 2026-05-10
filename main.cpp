#include <opencv2/opencv.hpp>

#include <cstdint>
#include <exception>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>


// Функція одного кроку 16-бітного LFSR
// LFSR — Linear Feedback Shift Register.
// Це зсувний регістр зі зворотним зв'язком, який генерує
// псевдовипадкову послідовність чисел.
//
// У цій реалізації використано 16-бітний регістр.
// Початковий стан регістра називається seed.
// Seed фактично є ключем шифрування.
//
// Важливо: seed не повинен дорівнювати 0, бо LFSR залишиться
// у нульовому стані і не буде генерувати нормальну послідовність.

std::uint16_t lfsrNext(std::uint16_t state)
{
    /*
     *       Використовується поліном:
     *       x^16 + x^14 + x^13 + x^11 + 1
     *
     *       У коді це реалізовано через XOR деяких бітів поточного стану.
     *       Новий біт записується у старший розряд, а весь регістр
     *       зсувається вправо.
     */
    std::uint16_t bit =
    static_cast<std::uint16_t>(
        ((state >> 0) ^ (state >> 2) ^ (state >> 3) ^ (state >> 5)) & 1
    );

    state = static_cast<std::uint16_t>((state >> 1) | (bit << 15));

    return state;
}


// Генерація таблиці перестановки блоків
// n    — кількість блоків зображення;
// seed — початковий стан LFSR.
//
// Результат:
// perm[srcIdx] = dstIdx
//
// Тобто блок з позиції srcIdx потрібно перенести у позицію dstIdx.

std::vector<int> generatePermutation(int n, std::uint16_t seed)
{
    if (seed == 0)
    {
        throw std::runtime_error("Помилка: seed не може бути 0 для LFSR.");
    }

    std::vector<int> perm(static_cast<std::size_t>(n));

    // Заповнюємо початкову таблицю: 0, 1, 2, 3, ...
    std::iota(perm.begin(), perm.end(), 0);

    std::uint16_t state = seed;

    /*
     *       Для перемішування використовується алгоритм Fisher-Yates.
     *       Але випадкове число береться не з rand(), а з LFSR.
     *
     *       LFSR формує псевдовипадкову
     *       послідовність, яка задає порядок перестановки частин зображення.
     */
    for (int i = n - 1; i > 0; --i)
    {
        state = lfsrNext(state);

        int j = static_cast<int>(state % static_cast<std::uint16_t>(i + 1));

        std::swap(perm[static_cast<std::size_t>(i)],
                  perm[static_cast<std::size_t>(j)]);
    }

    return perm;
}

// Обрізання зображення до розміру, який рівно ділиться на сітку
// Наприклад, якщо використовується сітка 12 x 16,
// ширина має ділитися на 16, а висота — на 12.
//
cv::Mat cropToGrid(const cv::Mat& img, int rows, int cols)
{
    int newWidth = (img.cols / cols) * cols;
    int newHeight = (img.rows / rows) * rows;

    cv::Rect roi(0, 0, newWidth, newHeight);

    return img(roi).clone();
}

// Шифрування зображення
// 1. Обрізаємо зображення так, щоб воно ділилося на сітку.
// 2. Ділимо зображення на rows x cols блоків.
// 3. Генеруємо permutation table за допомогою LFSR.
// 4. Кожен блок переносимо на нову позицію.
// 5. Отримуємо зашифроване зображення.

cv::Mat encryptImage(const cv::Mat& input, int rows, int cols, std::uint16_t seed)
{
    cv::Mat img = cropToGrid(input, rows, cols);
    cv::Mat encrypted = cv::Mat::zeros(img.size(), img.type());

    int blockW = img.cols / cols;
    int blockH = img.rows / rows;

    int nBlocks = rows * cols;

    std::vector<int> perm = generatePermutation(nBlocks, seed);

    for (int srcIdx = 0; srcIdx < nBlocks; ++srcIdx)
    {
        int dstIdx = perm[static_cast<std::size_t>(srcIdx)];

        int srcRow = srcIdx / cols;
        int srcCol = srcIdx % cols;

        int dstRow = dstIdx / cols;
        int dstCol = dstIdx % cols;

        cv::Rect srcRect(srcCol * blockW, srcRow * blockH, blockW, blockH);
        cv::Rect dstRect(dstCol * blockW, dstRow * blockH, blockW, blockH);

        img(srcRect).copyTo(encrypted(dstRect));
    }

    return encrypted;
}


// Дешифрування зображення
// Для дешифрування генерується така сама таблиця перестановки,
// бо використовується той самий seed.
//

cv::Mat decryptImage(const cv::Mat& encryptedInput, int rows, int cols, std::uint16_t seed)
{
    cv::Mat encrypted = cropToGrid(encryptedInput, rows, cols);
    cv::Mat decrypted = cv::Mat::zeros(encrypted.size(), encrypted.type());

    int blockW = encrypted.cols / cols;
    int blockH = encrypted.rows / rows;

    int nBlocks = rows * cols;

    std::vector<int> perm = generatePermutation(nBlocks, seed);

    for (int srcIdx = 0; srcIdx < nBlocks; ++srcIdx)
    {
        int dstIdx = perm[static_cast<std::size_t>(srcIdx)];

        int srcRow = srcIdx / cols;
        int srcCol = srcIdx % cols;

        int dstRow = dstIdx / cols;
        int dstCol = dstIdx % cols;

        cv::Rect srcRect(srcCol * blockW, srcRow * blockH, blockW, blockH);
        cv::Rect dstRect(dstCol * blockW, dstRow * blockH, blockW, blockH);

        encrypted(dstRect).copyTo(decrypted(srcRect));
    }

    return decrypted;
}

// Обчислення схожості між двома зображеннями

// Для оцінки використовується коефіцієнт кореляції
// Якщо схожість між оригіналом і зашифрованим зображенням мала,
// то шифрування добре приховує структуру кадру.
// Якщо схожість між оригіналом і дешифрованим зображенням близька
// до 100%, то дешифрування виконано правильно.
double similarityPercent(const cv::Mat& img1, const cv::Mat& img2)
{
    if (img1.empty() || img2.empty())
    {
        return 0.0;
    }

    if (img1.size() != img2.size() || img1.type() != img2.type())
    {
        return 0.0;
    }

    cv::Mat a;
    cv::Mat b;

    img1.convertTo(a, CV_64F);
    img2.convertTo(b, CV_64F);

    // Перетворюємо зображення у один довгий рядок значень.
    a = a.reshape(1, 1);
    b = b.reshape(1, 1);

    cv::Scalar meanA;
    cv::Scalar stdA;
    cv::Scalar meanB;
    cv::Scalar stdB;

    cv::meanStdDev(a, meanA, stdA);
    cv::meanStdDev(b, meanB, stdB);

    cv::Mat aCentered = a - meanA[0];
    cv::Mat bCentered = b - meanB[0];

    double numerator = aCentered.dot(bCentered);
    double denominator = cv::norm(aCentered) * cv::norm(bCentered);

    if (denominator == 0.0)
    {
        return 0.0;
    }

    double corr = numerator / denominator;

    return std::abs(corr) * 100.0;
}

cv::Mat makeComparisonImage(const cv::Mat& original,
                            const cv::Mat& encrypted,
                            const cv::Mat& decrypted)
{
    cv::Mat result;

    std::vector<cv::Mat> images;
    images.push_back(original);
    images.push_back(encrypted);
    images.push_back(decrypted);

    cv::hconcat(images, result);

    return result;
}

int main(int argc, char* argv[])
{
    // вхідне зображення
    std::string inputPath = "test.png";

    int rows = 12;
    int cols = 16;

    std::uint16_t seed = 44257;

    try
    {
        if (argc >= 2)
        {
            inputPath = argv[1];
        }

        if (argc >= 4)
        {
            rows = std::stoi(argv[2]);
            cols = std::stoi(argv[3]);
        }

        if (argc >= 5)
        {
            int seedValue = std::stoi(argv[4]);

            if (seedValue < 0 || seedValue > 65535)
            {
                throw std::runtime_error("Seed має бути в діапазоні 1...65535.");
            }

            seed = static_cast<std::uint16_t>(seedValue);
        }

        if (rows <= 0 || cols <= 0)
        {
            throw std::runtime_error("Кількість рядків і стовпців має бути більшою за 0.");
        }

        cv::Mat original = cv::imread(inputPath, cv::IMREAD_COLOR);

        if (original.empty())
        {
            throw std::runtime_error("Не вдалося відкрити файл: " + inputPath);
        }

        original = cropToGrid(original, rows, cols);

        cv::Mat encrypted = encryptImage(original, rows, cols, seed);
        cv::Mat decrypted = decryptImage(encrypted, rows, cols, seed);

        bool encryptedSaved = cv::imwrite("encrypted.png", encrypted);
        bool decryptedSaved = cv::imwrite("decrypted.png", decrypted);

        cv::Mat comparison = makeComparisonImage(original, encrypted, decrypted);
        bool comparisonSaved = cv::imwrite("comparison.png", comparison);

        if (!encryptedSaved || !decryptedSaved || !comparisonSaved)
        {
            throw std::runtime_error("Помилка запису результатів у файли.");
        }

        double simOriginalEncrypted = similarityPercent(original, encrypted);
        double simOriginalDecrypted = similarityPercent(original, decrypted);

        std::cout << "Program finished successfully." << std::endl;
        std::cout << "Input image: " << inputPath << std::endl;
        std::cout << "Grid: " << rows << " x " << cols << std::endl;
        std::cout << "Number of blocks: " << rows * cols << std::endl;
        std::cout << "LFSR seed: " << seed << std::endl;
        std::cout << "Original vs encrypted similarity: "
        << simOriginalEncrypted << " %" << std::endl;
        std::cout << "Original vs decrypted similarity: "
        << simOriginalDecrypted << " %" << std::endl;

        std::cout << "Saved files:" << std::endl;
        std::cout << "  encrypted.png" << std::endl;
        std::cout << "  decrypted.png" << std::endl;
        std::cout << "  comparison.png" << std::endl;
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
