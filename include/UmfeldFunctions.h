/*
 * Umfeld
 *
 * This file is part of the *Umfeld* library (https://codeberg.org/Umfeld/umfeld).
 * Copyright (c) 2025 Dennis P Paul.
 *
 * This library is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3.
 *
 * This library is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <regex>
#include <iomanip>
#include <glm/glm.hpp>

#include "UmfeldFunctionsAdditional.h"
#include "UmfeldTypes.h"
#include "PGraphics.h"

#ifndef M_PI
#define M_PI 3.141592653589793238462643383279502884L
#endif

namespace umfeld {

    class PFont;

#define FLUSH_PRINT

    // ## Data

    // ### Conversion

    // NOTE templated functions with more than one parameter are also provided as float function.

    inline std::string binary(const int value) {
        return std::bitset<32>(value).to_string(); // 32-bit representation
    }

    inline std::string binary(const unsigned char value) {
        return std::bitset<8>(value).to_string(); // 8-bit representation
    }

    inline std::string binary(const char value) {
        return std::bitset<8>(static_cast<unsigned char>(value)).to_string();
    }

    inline std::string binary(const uint32_t color) {
        return std::bitset<32>(color).to_string(); // 32-bit RGBA representation
    }

    template<typename T>
    std::string hex(T value, const int width = sizeof(T) * 2) {
        std::stringstream ss;
        ss << std::hex << std::uppercase << std::setfill('0') << std::setw(width) << static_cast<uint64_t>(value);
        return ss.str();
    }

    inline std::string hex(const char value) {
        return hex(static_cast<unsigned char>(value), 2);
    }

    inline std::string hex(const unsigned char value) {
        return hex(static_cast<int>(value), 2);
    }

    inline std::string hex(const uint32_t color) {
        return hex(color, 8);
    }

    template<typename... Args>
    std::string str(const Args&... args) {
        std::ostringstream oss;
        (oss << ... << args);
        return oss.str();
    }

    inline int unbinary(const std::string& binaryStr) {
        return static_cast<int>(std::bitset<32>(binaryStr).to_ulong());
    }

    inline int unhex(const std::string& hexStr) {
        int               value;
        std::stringstream ss;
        ss << std::hex << hexStr;
        ss >> value;
        return value;
    }

    // ### String Functions

    std::string                           join(const std::vector<std::string>& strings, const std::string& separator);
    std::vector<std::string>              match(const std::string& text, const std::regex& regexp);
    std::vector<std::vector<std::string>> matchAll(const std::string& text, const std::regex& regexp);
    std::string                           nf(float num, int digits = 2);
    std::string                           nf(double num, int digits = 2);
    std::string                           nf(float num, int left, int right);
    std::string                           nf(int num, int digits = 2);
    std::string                           nfc(int num);
    std::string                           nfc(float num, int right);
    std::string                           nfp(float num, int digits = 2);
    std::string                           nfp(float num, int left, int right);
    std::string                           nfs(float num, int left, int right);
    std::string                           nfs(float num, int digits = 2);
    std::string                           nfs(int num, int digits = 2);
    std::vector<std::string>              split(const std::string& str, const std::string& delimiter);
    std::vector<std::string>              splitTokens(const std::string& str, const std::string& tokens);
    std::string                           trim(const std::string& str);

    // ## Input

    // ### Files

    std::vector<uint8_t>     loadBytesFromURL(const std::string& url);
    std::vector<uint8_t>     loadBytesFromFile(const std::string& file_path);
    std::vector<uint8_t>     loadBytes(const std::string& file_path);
    std::string              loadString(const std::string& file_path);
    std::vector<std::string> loadStrings(const std::string& file_path);
    std::string              selectFolder(const std::string& prompt);
    std::string              selectInput(const std::string& prompt);

    // ### Time & Date

    int       day();
    int       hour();
    long long millis();
    int       minute();
    int       month();
    int       second();
    int       year();

    // ## Typography

    PFont* loadFont(const std::string& file, float size);
    PFont* loadFont(const std::string& file, float size, const std::string& character_atlas);

    // ## Rendering

    PGraphics* createGraphics(int width, int height, int renderer = DEFAULT);
    PGraphics* createGraphics(int width, int height, int renderer, const std::string& filename);
    /**
     * @brief Create an offscreen PGraphics with an explicit pixel format.
     *
     * Use PixelFormat::RGBA16F or PixelFormat::RGBA32F for HDR/float data
     * such as SDF distance fields or radiance cascades.  The default
     * PixelFormat::RGBA8 is equivalent to the two-argument overload.
     *
     * @code
     *   PGraphics* hdrFbo = createGraphics(1920, 1080, PixelFormat::RGBA16F);
     * @endcode
     */
    PGraphics* createGraphics(int width, int height, PixelFormat format);
    void       hint(Hint property);

    // ## Image

    // ### Loading & Displaying

    PImage* loadImage(const std::string& file);

    // ## Output

    // ### Files

    void saveString(const std::string& file_path, const std::string& content, bool append = false);
    bool saveStrings(const std::string& file_path, const std::vector<std::string>& lines, bool append = false);
    bool saveBytes(const std::string& file_path, const std::vector<uint8_t>& data, bool append = false);

    // ### Text Area

    template<typename... Args>
    void print(const Args&... args) {
        std::ostringstream os;
        ((os << to_printable(args)), ...);
        std::cout << os.str();
#ifdef FLUSH_PRINT
        std::flush(std::cout);
#endif
    }

    template<typename... Args>
    void println(const Args&... args) {
        std::ostringstream os;
        ((os << to_printable(args)), ...);
        std::cout << os.str() << std::endl;
#ifdef FLUSH_PRINT
        std::flush(std::cout);
#endif
    }

    template<typename T>
    void printArray(const std::vector<T>& vec) {
        for (size_t i = 0; i < vec.size(); ++i) {
            std::cout << "[" << i << "] " << vec[i] << std::endl;
        }
#ifdef FLUSH_PRINT
        std::flush(std::cout);
#endif
    }

    // ### Image

    void saveFrame();
    void saveFrame(bool use_logical_size);
    void saveFrame(const std::string& filename);
    void saveFrame(const std::string& filename, bool use_logical_size);

    // ## Color

    // ### Creating & Reading

    // moved to `UmfeldFunctions.h` // TODO link to header file in comment

    // ## Environment

    void size(int width, int height, Renderer renderer = RENDERER_DEFAULT);
    void cursor();
    void cursor(const PImage* img, int x, int y);
    void noCursor();

    void fullScreen(int width = 0, int height = 0, int display = DEFAULT);
    void windowed();

    // ## Math

    // ### Calculation

    template<typename T>
    T constrain(T value, T minVal, T maxVal) {
        return std::clamp(value, minVal, maxVal);
    }

    inline float constrain(const float value, const float minVal, const float maxVal) {
        return std::clamp(value, minVal, maxVal);
    }

    template<typename T>
    T lerp(T start, T stop, float amt) {
        return start + amt * (stop - start);
    }

    inline float lerp(const float start, const float stop, const float amt) {
        return lerp<float>(start, stop, amt);
    }

    template<typename T, typename... Args>
    T max(T first, Args... args) {
        return std::max({first, args...});
    }

    inline float max(const float first, const float second) {
        return std::max(first, second);
    }

    template<typename T, typename... Args>
    T min(T first, Args... args) {
        return std::min({first, args...});
    }

    inline float min(const float first, const float second) {
        return std::min(first, second);
    }

    template<typename T>
    T norm(T value, T start, T stop) {
        return (stop != start) ? static_cast<float>(value - start) / (stop - start) : 0.0f;
    }

    inline float norm(const float value, const float start, const float stop) {
        return norm<float>(value, start, stop);
    }

    template<typename T>
    T sq(T value) {
        return value * value;
    }

    template<typename T>
    T map(const T value,
          const T start0,
          const T stop0,
          const T start1,
          const T stop1) {
        const T a = value - start0;
        const T b = stop0 - start0;
        const T c = stop1 - start1;
        const T d = a / b;
        const T e = d * c;
        return e + start1;
    }

    inline float map(const float value, const float start0, const float stop0, const float start1, const float stop1) {
        return map<float>(value, start0, stop0, start1, stop1);
    }

    template<typename T>
    T dist(T x1, T y1, T x2, T y2) {
        T dx = x2 - x1;
        T dy = y2 - y1;
        return std::sqrt(dx * dx + dy * dy);
    }

    inline float dist(const float x1, const float y1, const float x2, const float y2) {
        return dist<float>(x1, y1, x2, y2);
    }

    template<typename T>
    T dist(T x1, T y1, T z1, T x2, T y2, T z2) {
        T dx = x2 - x1;
        T dy = y2 - y1;
        T dz = z2 - z1;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    inline float dist(const float x1, const float y1, const float z1, const float x2, const float y2, const float z2) {
        return dist<float>(x1, y1, z1, x2, y2, z2);
    }

    template<typename T>
    T mag(T a, T b) {
        return std::sqrt(a * a + b * b);
    }

    inline float mag(const float a, const float b) {
        return mag<float>(a, b);
    }

    template<typename T>
    T mag(T a, T b, T c) {
        return std::sqrt(a * a + b * b + c * c);
    }

    inline float mag(const float a, const float b, const float c) {
        return mag<float>(a, b, c);
    }

    // ### Trigonometry

    float degrees(float radians);
    float radians(float degrees);

    // ### Random

    void  noiseSeed(int seed);
    float noise(float x);
    float noise(float x, float y);
    float noise(float x, float y, float z);
    float randomGaussian();
    float random(float max = 1.0f);
    float random(float min, float max);

    // ## Structure

    void exit();
    void noLoop();
    void redraw();
    void thread(void (*func)());

    void setLocation(int x, int y);
    void setTitle(const std::string& title);

    // ( part of original processing but not in the Reference )

    std::string sketchPath();
    std::string resolve_data_path(const std::string& path);

    FrameStatistics get_frame_statistics();
} // namespace umfeld
