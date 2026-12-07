/*
 * Copyright (c) 2020 - 2026 ThorVG project. All rights reserved.

 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:

 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.

 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <iostream>
#include <stdlib.h>
#include <string.h>
#include <memory>
#include <cmath>
#include <thorvg.h>
#include <vector>
#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
#else
    #include <dirent.h>
    #include <unistd.h>
    #include <sys/stat.h>
#endif

#define WIDTH_8K 7680
#define HEIGHT_8K 4320
#define SIZE_8K 33177600 //WIDTH_8K x HEIGHT_8K

using namespace std;
using namespace tvg;

struct App
{
public:
    ~App() { free(full); }  // free realpath() or _fullpath()

    int setup(int argc, char** argv)
    {
        vector<const char*> paths;

        for (int i = 1; i < argc; i++) {
            const char* p = argv[i];
            if (*p == '-') {
                //flags
                const char* p_arg = (i + 1 < argc) ? argv[++i] : nullptr;
                if (p[1] == 'r') {
                    //image resolution
                    if (!p_arg) {
                        cout << "Error: Missing resolution attribute. Expected eg. -r 200x200." << endl;
                        return 1;
                    }

                    const char* x = strchr(p_arg, 'x');
                    if (x) {
                        width = atoi(p_arg);
                        height = atoi(x + 1);
                    }
                    if (!x || width <= 0 || height <= 0) {
                        cout << "Error: Resolution (" << p_arg << ") is corrupted. Expected eg. -r 200x200." << endl;
                        return 1;
                    }

                } else if (p[1] == 'b') {
                    //image background color
                    if (!p_arg) {
                        cout << "Error: Missing background color attribute. Expected eg. -b fa7410." << endl;
                        return 1;
                    }

                    bgColor = (uint32_t) strtol(p_arg, NULL, 16);

                } else {
                    cout << "Warning: Unknown flag (" << p << ")." << endl;
                }
            } else {
                //arguments
                paths.push_back(p);
            }
        }

        if (paths.empty()) return help();

        if (Initializer::init() != Result::Success) return 1;
        if (Text::load(FONT_DIR "/PublicSans-Regular.ttf") != Result::Success) {
            cerr << "Warning: Couldn't load the default font. Check the font path and enable ThorVG's TTF loader. Text may be missing." << endl;
        }

        int ret = 0;
        for (auto path : paths) {
            auto fullPath = realPath(path);
            if (!fullPath) {
                cout << "Error: Invalid file or path name: \"" << path << "\"" << endl;
                continue;
            }

            if (isDirectory(fullPath)) {
                cout << "Trying load from directory \"" << fullPath << "\"." << endl;
                if ((ret = handleDirectory(fullPath))) break;
            } else if (svgFile(path)) {
                if ((ret = convert(fullPath))) break;
            } else {
                cout << "Error: File \"" << path << "\" is not a proper svg file." << endl;
            }
        }

        if (Initializer::term() != Result::Success) return 1;
        return ret;
    }

private:
    uint32_t bgColor = 0xffffffff;
    uint32_t width = 0;
    uint32_t height = 0;
    char* full = nullptr;  // full path

private:
    int help()
    {
        cout << "Usage:\n   tvg-svg2png [SVG file] or [SVG folder] [-r resolution] [-b bgColor]\n\nFlags:\n    -r set the output image resolution.\n    -b set the output image background color.\n\nExamples:\n    $ tvg-svg2png input.svg\n    $ tvg-svg2png input.svg -r 200x200\n    $ tvg-svg2png input.svg -r 200x200 -b ff00ff\n    $ tvg-svg2png input1.svg input2.svg -r 200x200 -b ff00ff\n    $ tvg-svg2png . -r 200x200\n\nNote:\n    In the case, where the width and height in the SVG file determine the size of the image in resolution higher than 8k (7680 x 4320), limiting the resolution to this value is enforced.\n\n";
        return 1;
    }

    bool svgFile(const char* path)
    {
        size_t length = strlen(path);
        return length > 4 && (strcmp(&path[length - 4], ".svg") == 0);
    }

    const char* realPath(const char* path)
    {
        //real path
        free(full);  // free previous if exist
#ifdef _WIN32
        full = _fullpath(NULL, path, 0);  // malloc() inside; free() in destructor
#else
        full = realpath(path, NULL);  // malloc() inside; free() in destructor
#endif
        return full;
    }

    bool isDirectory(const char* path)
    {
#ifdef _WIN32
        DWORD attr = GetFileAttributes(path);
        if (attr == INVALID_FILE_ATTRIBUTES)
          return false;

        return attr & FILE_ATTRIBUTE_DIRECTORY;
#else
        struct stat buf;

        if (stat(path, &buf) != 0) {
            return false;
        }

        return S_ISDIR(buf.st_mode);
#endif
    }

    bool convert(const char* in, const string& out)
    {
        auto picture = unique_ptr<Picture>(Picture::gen());
        if (picture->load(in) != Result::Success) return false;

        float w, h;
        picture->size(&w, &h);
        if (width && height) {
            w = static_cast<float>(width);
            h = static_cast<float>(height);
            picture->size(w, h);
        } else if (ceil(w) * ceil(h) > SIZE_8K) {
            float scale = w / h;
            if (scale > 1) {
                w = WIDTH_8K;
                h = floor(w / scale);
            } else {
                h = HEIGHT_8K;
                w = floor(h * scale);
            }
            cout << "Warning: The SVG width and/or height values exceed the 8k resolution. "
                    "To avoid the heap overflow, the conversion to the PNG file made in " << w << " x " << h << " resolution." << endl;
            picture->size(w, h);
        }

        auto saver = unique_ptr<Saver>(Saver::gen());

        //set a background color
        if (bgColor != 0xffffffff) {
            auto bg = Shape::gen();
            bg->fill((bgColor >> 16) & 0xff, (bgColor >> 8) & 0xff, bgColor & 0xff);
            bg->appendRect(0, 0, ceil(w), ceil(h));
            saver->background(bg);
        }
        if (saver->save(picture.release(), out.c_str(), 100) != Result::Success) return false;
        return saver->sync() == Result::Success;
    }

    int convert(const char* path)
    {
        if (!path) return 1;

        //destination png file
        const char* dot = strrchr(path, '.');
        if (!dot) return 1;
        string dst(path, dot - path);
        dst += ".png";

        if (convert(path, dst)) {
            cout << "Generated PNG file: " << dst << endl;
            return 0;
        }

        cout << "Failed Converting PNG file: " << path << endl;
        return 1;
    }

    int handleDirectory(const string& path)
    {
        //open directory
#ifdef _WIN32
        WIN32_FIND_DATA fd;
        HANDLE h = FindFirstFileEx((path + "\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, NULL, 0);
        if (h == INVALID_HANDLE_VALUE) {
            cout << "Couldn't open directory \"" << path.c_str() << "\"." << endl;
            return 1;
        }
        int ret = 0;
        do {
            if (*fd.cFileName == '.' || *fd.cFileName == '$') continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                string subpath = string(path);
                subpath += '\\';
                subpath += fd.cFileName;
                ret = handleDirectory(subpath);
                if (ret) break;

            } else {
                if (!svgFile(fd.cFileName)) continue;
                string fullpath = string(path);
                fullpath += '\\';
                fullpath += fd.cFileName;
                ret = convert(fullpath.c_str());
                if (ret) break;
            }
        } while (FindNextFile(h, &fd));

        FindClose(h);
#else
        DIR* dir = opendir(path.c_str());
        if (!dir) {
            cout << "Couldn't open directory \"" << path.c_str() << "\"." << endl;
            return 1;
        }

        //list directory
        int ret = 0;
        struct dirent* entry;
        while ((entry = readdir(dir)) != NULL) {
            if (*entry->d_name == '.' || *entry->d_name == '$') continue;
            if (entry->d_type == DT_DIR) {
                string subpath = string(path);
                subpath += '/';
                subpath += entry->d_name;
                ret = handleDirectory(subpath);
                if (ret) break;

            } else {
                if (!svgFile(entry->d_name)) continue;
                string fullpath = string(path);
                fullpath += '/';
                fullpath += entry->d_name;
                ret = convert(fullpath.c_str());
                if (ret) break;
            }
        }
        closedir(dir);
#endif
        return ret;
    }
};

int main(int argc, char** argv)
{
    App app;
    return app.setup(argc, argv);
}
