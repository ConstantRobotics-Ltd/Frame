![frame_web_logo](./static/frame_web_logo.png)



# **Frame C++ library**

**v5.2.0**



# Table of contents

- [Overview](#overview)
- [Versions](#versions)
- [Library files](#library-files)
- [Frame class description](#frame-class-description)
  - [Frame class declaration](#frame-class-declaration)
  - [Constructor with parameters](#constructor-with-parameters)
  - [Copy constructor](#copy-constructor)
  - [Copy operator](#copy-operator)
  - [getVersion method](#getversion-method)
  - [Compare operator equal](#compare-operator-equal)
  - [Compare operator not equal](#compare-operator-not-equal)
  - [cloneTo method](#cloneto-method)
  - [release method](#release-method)
  - [serialize method](#serialize-method)
  - [deserialize method](#deserialize-method)
- [Data structures](#data-structures)
  - [Fourcc enum](#fourcc-enum)
  - [MAKE_FOURCC_CODE macro](#make_fourcc_code-macro)
- [Build and connect to your project](#build-and-connect-to-your-project)
  - [Build stand alone](#build-stand-alone)
  - [CMake options](#cmake-options)
  - [Connect to your project](#connect-to-your-project)
- [Portability](#portability)
- [Example](#example)



# Overview

The **Frame** library describes one video frame. The **Frame** class holds the attributes of a frame (width, height, pixel format, data size, the ID of the frame and the ID of the video source) and a pointer to its data. The class allocates the memory for the pixel format, copies, clones and compares frames, writes a frame into a buffer and reads it from a buffer, for example to send it to another program. The **Fourcc** enum lists the pixel formats. The other libraries of the RapidPixel SDK exchange video frames with this class. The library uses the C++17 standard and has no dependencies. It is built with CMake for Linux (GCC and Clang) and for Windows (MSVC) and needs no other software in the operating system.

**Frame** is general-purpose software: it is not tied to any sector or application, and the developer of a program decides what the program does with it.



# Versions

**Table 1** - Library versions.

| Version | Release date | What's new                                                   |
| ------- | ------------ | ------------------------------------------------------------ |
| 1.0.0   | 08.09.2020   | First Frame class version in VideoDataStructures repository. |
| 2.0.0   | 19.11.2020   | Transformation matrix added.                                 |
| 3.0.0   | 20.12.2020   | Added NV12 pixel format.                                     |
| 4.0.0   | 20.01.2023   | - Interface changed. <br />- Added new pixel formats.<br />- Added shared_ptr for frame data.<br />- Added new methods for copy and compare data.<br />- Added new method for serialization and deserialization frame data.<br />- Tests changed. |
| 5.0.0   | 19.03.2023   | - shared_ptr replaced by normal pointer.<br />- Documentation updated. |
| 5.0.1   | 29.05.2023   | - Pixel format description (NV12 and NV21) mistake fixed.    |
| 5.0.2   | 22.06.2023   | - Repository made public.                                    |
| 5.0.3   | 22.06.2023   | - Added build guide.                                         |
| 5.0.4   | 06.07.2023   | - Documentation updated.                                     |
| 5.0.5   | 12.11.2023   | - Fixed errors serialization/deserialization functions.      |
| 5.0.6   | 14.12.2023   | - Memory leakage from "=" operator fixed.                    |
| 5.0.7   | 19.03.2024   | - Type of data fields changes from uint32_t to int.          |
| 5.0.8   | 16.04.2024   | - Documentation updated.<br />- Method signatures optimizes. |
| 5.0.9   | 05.07.2024   | - CMake updated.                                             |
| 5.1.0   | 04.10.2026   | - Review of the class, errors fixed: <br />- `deserialize(...)` could write beyond the allocated memory (the data size of the serialized data is larger than the pixel format needs), could free the memory twice (unknown pixel format) and used negative or overflowing sizes.<br />- Copy operator and copy constructor: memory freed twice or used after it was freed (empty source, size 0, failed allocation), frames with a data size that does not match the pixel format (for example compressed frames without dimensions) were copied without data.<br />- `release()` resets the pointer to data.<br />- `cloneTo(...)` releases the memory of the destination frame (memory leak).<br />- Compare operators and `serialize(...)` do not dereference a null data pointer.<br />- Frame sizes are calculated in 64 bit, sizes that do not fit in an int give an empty frame.<br />- The copy operator and `deserialize(...)` do not change the frame if the memory can not be allocated.<br />- Version of the serialization format is independent of the library version (format 5.0, compatible with 5.0.x).<br />- Interface not changed.<br />- Tests extended. |
| 5.1.1   | 06.10.2026   | - `deserialize(...)`: use of released memory fixed if the serialized data is a part of the memory of the frame (the old memory was released before the data was copied), overlapping copy fixed if the memory of the frame is reused.<br />- `deserialize(...)` returns FALSE (does not throw `std::bad_alloc`) if the memory can not be allocated, as documented.<br />- Copy operator: overlapping copy fixed if the data of the source is a part of the memory of the destination.<br />- New memory is filled with zeros only behind the copied data.<br />- `MAKE_FOURCC_CODE` macro uses `static_cast`.<br />- Documentation: memory ownership and memory size rules.<br />- Tests extended (aliasing, all pixel formats), test data without `rand()`.<br />- Interface and class layout not changed (compatible with 5.0.x). |
| 5.1.2   | 14.12.2026   | - Exploit-mitigation flags in the build of the library: stack protector, `_FORTIFY_SOURCE=2` in optimized builds, stack-clash and control-flow protection if the compiler supports them for the target, full RELRO and a non-executable stack for a dynamic library on Linux, `/sdl`, `/GS` and `/guard:cf` with MSVC. |
| 5.2.0   | 01.01.2027   | - The methods `getVersion()` and `deserialize(...)` are marked `[[nodiscard]]`: the compiler gives a warning if the result is not used. The method `release()` does not throw, the method `serialize(...)` can be called for a constant frame.<br />- The operators **==** and **!=** are functions outside of the class. They also compare constant frames and temporary objects.<br />- The assignment operator cannot be called for a temporary object.<br />- `deserialize(...)` returns FALSE for a frame which needs more than 256 MB of memory if its data has less than one byte for every 1024 bytes of the memory.<br />- Example program added.<br />- CMake option of the fuzz target added.<br />- Code, tests and documentation follow the coding standards of the SDK. The format of the serialized data is not changed. |



# Library files

The library is a CMake project. The files of the repository:

```xml
CMakeLists.txt ----------------- Main CMake file of the repository.
README.md ---------------------- Documentation of the library.
.clang-tidy -------------------- Configuration of the static analysis.
.gitignore --------------------- List of files which are not stored in the repository.
src ---------------------------- Source code of the library.
    CMakeLists.txt ------------- CMake file of the library.
    Frame.h -------------------- Header file with the declaration of the class.
    Frame.cpp ------------------ Source code file of the library.
    FrameVersion.h ------------- Header file with the version of the library.
    FrameVersion.h.in ---------- File for CMake to generate the version header file.
test --------------------------- Test application.
    CMakeLists.txt ------------- CMake file of the test application.
    main.cpp ------------------- Source code file of the test application.
    fuzz ----------------------- Fuzz targets.
        CMakeLists.txt --------- CMake file of the fuzz targets.
        FuzzDeserialize.cpp ---- Fuzz target of the deserialize(...) method.
example ------------------------ The simplest example of the library usage.
    CMakeLists.txt ------------- CMake file of the example.
    main.cpp ------------------- Source code file of the example.
static ------------------------- Images of the documentation.
    frame_web_logo.png --------- Image at the beginning of this document.
    bgr_pixel_format.png ------- Layout of the bytes: BGR24.
    gray_pixel_format.png ------ Layout of the bytes: GRAY.
    nv12_pixel_format.png ------ Layout of the bytes: NV12.
    nv21_pixel_format.png ------ Layout of the bytes: NV21.
    rgb_pixel_format.png ------- Layout of the bytes: RGB24.
    uyvy_pixel_format.png ------ Layout of the bytes: UYVY.
    yu12_pixel_format.png ------ Layout of the bytes: YU12.
    yuv3_pixel_format.png ------ Layout of the bytes: YUV24.
    yuyv_pixel_format.png ------ Layout of the bytes: YUYV.
    yv12_pixel_format.png ------ Layout of the bytes: YV12.
```



# Frame class description



## Frame class declaration

The **Frame** class is declared in the **Frame.h** file in the namespace **rapidpixel**. The class is not thread-safe: an object must not be accessed from several threads at the same time without external synchronization. This includes the data which several frames use (clones). The methods do not wait.

**Owner of the data.** A frame owns the memory which the class allocated: the constructor with parameters, the copy constructor, the operator **=** and the [deserialize(...)](#deserialize-method) method allocate memory. The memory is released by the [release()](#release-method) method and by the destructor. A clone (see the [cloneTo(...)](#cloneto-method) method) and a frame whose **data** pointer was set by the program do not own their data: the data must stay valid as long as the frame uses it. The **data** pointer of a frame which owns memory must not be replaced: the [release()](#release-method) method is called first.

**Size of the memory.** The class allocates max(**size**, size of the pixel format) bytes. The bytes behind the copied data are 0. The size of the pixel format is width * height * 3 (RGB24, BGR24, YUV24), width * (height + height / 2) (NV12, NV21, YU12, YV12), width * height * 2 (YUYV, UYVY), width * height (GRAY) or width * height * 4 (JPEG, H264, HEVC: enough for the compressed data, but a JPEG image of a very small frame can be larger). A frame whose data size does not fit in **int32_t** is not supported.

Declaration of the class and of the comparison operators, which are functions outside of the class:

```cpp
class Frame
{
public:

    /// Default constructor.
    Frame() = default;

    /// Constructor with parameters.
    Frame(
            int32_t frameWidth, int32_t frameHeight, Fourcc pixelFormat,
            int32_t dataSize = 0, uint8_t* frameData = nullptr);

    /// Destructor.
    ~Frame();

    /// Copy constructor.
    Frame(Frame& src);

    /// Assignment operator: copies the attributes and the data.
    Frame& operator=(const Frame& src) &;

    /// Get the version of the library.
    [[nodiscard]] static std::string getVersion();

    /// Make a clone: the attributes and the pointer to the data are copied, the
    /// data is not copied.
    void cloneTo(Frame& dst);

    /// Release the memory and make the frame empty.
    void release() noexcept;

    /// Serialize the frame.
    void serialize(uint8_t* serializedData, int32_t& serializedSize) const;

    /// Deserialize a frame which serialize(...) wrote.
    [[nodiscard]] bool deserialize(
            uint8_t* serializedData, int32_t serializedSize);

    /// Width of the frame, pixels.
    int32_t width{0};
    /// Height of the frame, pixels.
    int32_t height{0};
    /// Pixel format of the data.
    Fourcc fourcc{Fourcc::YUV24};
    /// Data size: number of the valid bytes of the data.
    int32_t size{0};
    /// ID of the frame. The user sets it.
    int32_t frameId{0};
    /// ID of the video source. The user sets it.
    int32_t sourceId{0};
    /// Pointer to the data of the frame. It is nullptr if the frame is empty.
    uint8_t* data{nullptr};
};



/// Check if two frames are equal.
bool operator==(const Frame& left, const Frame& right);



/// Check if two frames are different.
bool operator!=(const Frame& left, const Frame& right);
```

**Table 2** - Fields of the **Frame** class.

| Field    | Type     | Description                                                  |
| -------- | -------- | ------------------------------------------------------------ |
| width    | int32_t  | Width of the frame, pixels. Default value: 0.                |
| height   | int32_t  | Height of the frame, pixels. Default value: 0.               |
| fourcc   | Fourcc   | Pixel format of the data according to [Fourcc](#fourcc-enum) enum. Default value: YUV24. |
| size     | int32_t  | Data size: number of the valid bytes of the data. Default value: 0. |
| frameId  | int32_t  | ID of the frame. The program sets it. Default value: 0.      |
| sourceId | int32_t  | ID of the video source. The program sets it. Default value: 0. |
| data     | uint8_t* | Pointer to the data of the frame. It is nullptr if the frame is empty. Default value: nullptr. |

A program which has the data of a frame in memory of its own can set the fields by itself. The frame does not own the data in this case. Example:

```cpp
constexpr int32_t WIDTH{640};
constexpr int32_t HEIGHT{480};
std::vector<uint8_t> pixels(static_cast<size_t>(WIDTH * HEIGHT));
rapidpixel::Frame frame{};
frame.width = WIDTH;
frame.height = HEIGHT;
frame.fourcc = rapidpixel::Fourcc::GRAY;
frame.size = WIDTH * HEIGHT;
frame.data = pixels.data();
```



## Constructor with parameters

The constructor allocates the memory for the width, the height and the pixel format and fills it with zeros. If data is given it is copied to the beginning of the memory. The frame is empty (it has no data, and its width, height and data size are 0) if the parameters are not valid: an unknown pixel format, a negative width or height, or a data size which does not fit in **int32_t**. A frame with the width or the height 0 is empty too. The constructor throws **std::bad_alloc** if the memory cannot be allocated. Constructor declaration:

```cpp
Frame(
        int32_t frameWidth, int32_t frameHeight, Fourcc pixelFormat,
        int32_t dataSize = 0, uint8_t* frameData = nullptr);
```

| Parameter   | Description                                                  |
| ----------- | ------------------------------------------------------------ |
| frameWidth  | Width of the frame, pixels.                                  |
| frameHeight | Height of the frame, pixels.                                 |
| pixelFormat | Pixel format of the data according to [Fourcc](#fourcc-enum) enum. |
| dataSize    | Size of the data to copy, bytes. The data is not copied if the size is negative or larger than the memory of the frame. |
| frameData   | Pointer to the data to copy. If nullptr nothing is copied, and the data size of the frame is the size of the pixel format. If the data is copied, **dataSize** is the data size of the frame. The pointer is used only during the call. |

Example:

```cpp
constexpr int32_t WIDTH{640};
constexpr int32_t HEIGHT{480};

// All bytes of the frame are 0.
const rapidpixel::Frame black{WIDTH, HEIGHT, rapidpixel::Fourcc::RGB24};
std::cout << "Data size: " << black.size << " bytes" << std::endl;

// The data of the program is copied into the memory of the frame.
std::vector<uint8_t> pixels(static_cast<size_t>(WIDTH * HEIGHT));
const rapidpixel::Frame gray{WIDTH, HEIGHT, rapidpixel::Fourcc::GRAY,
                             static_cast<int32_t>(pixels.size()),
                             pixels.data()};
std::cout << "Data size: " << gray.size << " bytes" << std::endl;
```

Console output:

```bash
Data size: 921600 bytes
Data size: 307200 bytes
```



## Copy constructor

The constructor makes a frame which has memory of its own with a copy of the data of another frame. The constructor takes a frame which is not constant: a constant frame is copied with the operator [=](#copy-operator). The constructor throws **std::bad_alloc** if the memory cannot be allocated. Constructor declaration:

```cpp
Frame(Frame& src);
```

| Parameter | Description                                                  |
| --------- | ------------------------------------------------------------ |
| src       | Frame to copy.                                               |

Example:

```cpp
constexpr int32_t WIDTH{640};
constexpr int32_t HEIGHT{480};
rapidpixel::Frame frame{WIDTH, HEIGHT, rapidpixel::Fourcc::RGB24};
const rapidpixel::Frame copy{frame};
```



## Copy operator

The operator **=** copies the attributes and the data of a frame. If this frame has data, the same width, height and pixel format as the source, and its data size is not smaller than the data size of the source, the data is copied into the memory which this frame uses. This applies also to a frame which does not own the memory: if this frame is a clone, the data of the original frame changes. Otherwise new memory is allocated. The data of the source can be a part of the memory of this frame. The operator throws **std::bad_alloc** if the memory cannot be allocated: this frame is not changed in this case. Operator declaration:

```cpp
Frame& operator=(const Frame& src) &;
```

| Parameter | Description                                                  |
| --------- | ------------------------------------------------------------ |
| src       | Frame to copy.                                               |

**Returns:** reference to this frame.

Example:

```cpp
constexpr int32_t WIDTH{640};
constexpr int32_t HEIGHT{480};
const rapidpixel::Frame frame{WIDTH, HEIGHT, rapidpixel::Fourcc::RGB24};
rapidpixel::Frame copy{};
copy = frame;
```



## getVersion method

The **getVersion()** method returns the version of the library. The method is static: it is called without an object of the class, from any thread. Method declaration:

```cpp
[[nodiscard]] static std::string getVersion();
```

**Returns:** string of the version in the form "MAJOR.MINOR.PATCH".

Example:

```cpp
std::cout << "Frame version: " << rapidpixel::Frame::getVersion()
          << std::endl;
```

Console output:

```bash
Frame version: 5.2.0
```



## Compare operator equal

The operator **==** compares the attributes and the data of two frames. The data of frames with the data size 0 or with a negative data size is not compared. Operator declaration:

```cpp
bool operator==(const Frame& left, const Frame& right);
```

| Parameter | Description                                                  |
| --------- | ------------------------------------------------------------ |
| left      | First frame.                                                 |
| right     | Second frame.                                                |

**Returns:** TRUE if all attributes and all bytes of the data are equal or FALSE if not.

Example:

```cpp
constexpr int32_t WIDTH{640};
constexpr int32_t HEIGHT{480};
rapidpixel::Frame first{WIDTH, HEIGHT, rapidpixel::Fourcc::RGB24};
rapidpixel::Frame second{first};
std::cout << ((first == second) ? "Equal" : "Different") << std::endl;

// Change one byte of the data.
constexpr size_t FIRST_BYTE{0U};
first.data[FIRST_BYTE] = 1U;
std::cout << ((first == second) ? "Equal" : "Different") << std::endl;
```

Console output:

```bash
Equal
Different
```



## Compare operator not equal

The operator **!=** compares two frames as the operator [==](#compare-operator-equal) does. Operator declaration:

```cpp
bool operator!=(const Frame& left, const Frame& right);
```

| Parameter | Description                                                  |
| --------- | ------------------------------------------------------------ |
| left      | First frame.                                                 |
| right     | Second frame.                                                |

**Returns:** TRUE if an attribute or a byte of the data is different or FALSE if the frames are equal.



## cloneTo method

The **cloneTo(...)** method makes a clone: the attributes and the pointer to the data are copied, the data is not copied. The memory which the output frame owned before is released. The clone does not own the data: the pointer is valid until this frame releases its memory or gets new memory. Method declaration:

```cpp
void cloneTo(Frame& dst);
```

| Parameter | Description                                                  |
| --------- | ------------------------------------------------------------ |
| dst       | Output frame.                                                |

Example:

```cpp
constexpr int32_t WIDTH{640};
constexpr int32_t HEIGHT{480};
rapidpixel::Frame frame{WIDTH, HEIGHT, rapidpixel::Fourcc::RGB24};
rapidpixel::Frame clone{};
frame.cloneTo(clone);

// The clone shows every change of the data.
constexpr size_t FIRST_BYTE{0U};
frame.data[FIRST_BYTE] = 1U;
std::cout << "First byte of the clone: "
          << static_cast<uint32_t>(clone.data[FIRST_BYTE]) << std::endl;
```

Console output:

```bash
First byte of the clone: 1
```



## release method

The **release()** method releases the memory and makes the frame empty. The width, the height, the data size and the IDs are 0 after the call, the pixel format stays. The data of a frame which does not own its data is not released: only the pointer is set to nullptr. Method declaration:

```cpp
void release() noexcept;
```



## serialize method

The **serialize(...)** method writes the frame into a buffer: a header of 26 bytes and the data of the frame. A frame without data has the data size 0 in the header. Method declaration:

```cpp
void serialize(uint8_t* serializedData, int32_t& serializedSize) const;
```

| Parameter      | Description                                                  |
| -------------- | ------------------------------------------------------------ |
| serializedData | Pointer to the output buffer. The method cannot check its size: the buffer must have at least 26 bytes more than the data size of the frame and must not overlap the data of the frame. If nullptr the frame is not serialized. The pointer is used only during the call. |
| serializedSize | Size of the serialized data, bytes. It is 0 if the frame is not serialized: the pointer is nullptr, or the size does not fit in **int32_t**. |

**Table 3** - Serialized data. The numbers of 4 bytes are stored with the least significant byte first.

| Position | Size, bytes | Value                                                        |
| -------- | ----------- | ------------------------------------------------------------ |
| 0        | 1           | Major version of the format: 5. The version of the format is not the version of the library. |
| 1        | 1           | Minor version of the format: 0.                              |
| 2        | 4           | Width of the frame.                                          |
| 6        | 4           | Height of the frame.                                         |
| 10       | 4           | Pixel format: the value of [Fourcc](#fourcc-enum) enum.      |
| 14       | 4           | Data size.                                                   |
| 18       | 4           | ID of the frame.                                             |
| 22       | 4           | ID of the video source.                                      |
| 26       | data size   | Data of the frame.                                           |

Example:

```cpp
constexpr int32_t WIDTH{640};
constexpr int32_t HEIGHT{480};
constexpr size_t HEADER_SIZE{26U};
const rapidpixel::Frame frame{WIDTH, HEIGHT, rapidpixel::Fourcc::GRAY};
std::vector<uint8_t> buffer(static_cast<size_t>(frame.size) + HEADER_SIZE);
int32_t serializedSize{0};
frame.serialize(buffer.data(), serializedSize);
std::cout << "Serialized data size: " << serializedSize << " bytes"
          << std::endl;
```

Console output:

```bash
Serialized data size: 307226 bytes
```



## deserialize method

The **deserialize(...)** method reads a frame which the [serialize(...)](#serialize-method) method wrote. The data is not trusted: the method checks the version of the format, the pixel format, the width, the height and the data size before it changes the frame, and it never reads outside of the given size. The memory is used again or allocated as the operator [=](#copy-operator) does. The serialized data can be a part of the memory of this frame. The size of the memory depends on the pixel format, the width and the height of the header. A frame which needs more than 268435456 bytes (256 MB) of memory is accepted only if it has at least one byte of data for every 1024 bytes of the memory: a short message cannot make a program allocate gigabytes. A program which needs a smaller limit checks the width (bytes 2 - 5) and the height (bytes 6 - 9) before the call. Method declaration:

```cpp
[[nodiscard]] bool deserialize(
        uint8_t* serializedData, int32_t serializedSize);
```

| Parameter      | Description                                                  |
| -------------- | ------------------------------------------------------------ |
| serializedData | Pointer to the serialized data. The method does not change the data. If nullptr the method returns FALSE. The pointer is used only during the call. |
| serializedSize | Size of the serialized data, bytes: the number of bytes which can be read from the pointer. |

**Returns:** TRUE if the frame is deserialized or FALSE if not (the pointer is nullptr, the header is not complete, the version of the format or the pixel format is unknown, the width or the height is negative, the size of the pixel format does not fit in **int32_t**, the data size of the header is not the number of the bytes behind the header, the data is too short for the memory which the frame needs, or the memory cannot be allocated). If FALSE is returned the frame is not changed.

Example:

```cpp
constexpr int32_t WIDTH{640};
constexpr int32_t HEIGHT{480};
constexpr size_t HEADER_SIZE{26U};
rapidpixel::Frame frame{WIDTH, HEIGHT, rapidpixel::Fourcc::GRAY};
std::vector<uint8_t> buffer(static_cast<size_t>(frame.size) + HEADER_SIZE);
int32_t serializedSize{0};
frame.serialize(buffer.data(), serializedSize);

rapidpixel::Frame deserialized{};
if (!deserialized.deserialize(buffer.data(), serializedSize))
{
    std::cerr << "Can't deserialize the frame" << std::endl;
    return false;
}
std::cout << ((frame == deserialized) ? "Equal" : "Different") << std::endl;
```

Console output:

```bash
Equal
```



# Data structures



## Fourcc enum

The enum lists the pixel formats of a frame. It is declared in the **Frame.h** file. The value of a format is its FOURCC code: the codes of four characters, the first character is the least significant byte. Enum declaration:

```cpp
enum class Fourcc : int32_t
{
    /// RGB, 3 bytes per pixel in the order R, G, B. Characters: "RGB3".
    RGB24 = 0x33424752,
    /// BGR, 3 bytes per pixel in the order B, G, R. Characters: "BGR3".
    BGR24 = 0x33524742,
    /// YUV 4:2:2, 4 bytes per 2 pixels in the order Y, U, Y, V. Characters:
    /// "YUYV".
    YUYV = 0x56595559,
    /// YUV 4:2:2, 4 bytes per 2 pixels in the order U, Y, V, Y. Characters:
    /// "UYVY".
    UYVY = 0x59565955,
    /// Grayscale, 1 byte per pixel. Characters: "GRAY".
    GRAY = 0x59415247,
    /// YUV 4:4:4, 3 bytes per pixel in the order Y, U, V. Characters: "YUV3".
    YUV24 = 0x33565559,
    /// YUV 4:2:0, a plane of Y and a plane of pairs U, V. Characters: "NV12".
    NV12 = 0x3231564E,
    /// YUV 4:2:0, a plane of Y and a plane of pairs V, U. Characters: "NV21".
    NV21 = 0x3132564E,
    /// YUV 4:2:0, the planes Y, U and V. Characters: "YU12".
    YU12 = 0x32315559,
    /// YUV 4:2:0, the planes Y, V and U. Characters: "YV12".
    YV12 = 0x32315659,
    /// Compressed frame: JPEG. Characters: "JPEG".
    JPEG = 0x4745504A,
    /// Compressed frame: H.264. Characters: "H264".
    H264 = 0x34363248,
    /// Compressed frame: H.265 (HEVC). Characters: "HEVC".
    HEVC = 0x43564548
};
```

**Table 4** - Layout of the bytes of the pixel formats: a frame of 4 x 4 pixels.

| ![rgb](./static/rgb_pixel_format.png)**RGB24**  | ![bgr](./static/bgr_pixel_format.png)**BGR24**  |
| ----------------------------------------------- | ----------------------------------------------- |
| ![yuv](./static/yuv3_pixel_format.png)**YUV24** | ![gray](./static/gray_pixel_format.png)**GRAY** |
| ![yuyv](./static/yuyv_pixel_format.png)**YUYV** | ![uyvy](./static/uyvy_pixel_format.png)**UYVY** |
| ![nv12](./static/nv12_pixel_format.png)**NV12** | ![nv21](./static/nv21_pixel_format.png)**NV21** |
| ![yu12](./static/yu12_pixel_format.png)**YU12** | ![yv12](./static/yv12_pixel_format.png)**YV12** |

The documentation of the Linux kernel (V4L2) describes these formats in detail: [RGB24](https://docs.kernel.org/userspace-api/media/v4l/pixfmt-rgb.html#v4l2-pix-fmt-rgb24), [BGR24](https://docs.kernel.org/userspace-api/media/v4l/pixfmt-rgb.html#v4l2-pix-fmt-bgr24), [YUYV](https://docs.kernel.org/userspace-api/media/v4l/pixfmt-packed-yuv.html#v4l2-pix-fmt-yuyv), [UYVY](https://docs.kernel.org/userspace-api/media/v4l/pixfmt-packed-yuv.html#v4l2-pix-fmt-vyuy), [GRAY](https://docs.kernel.org/userspace-api/media/v4l/pixfmt-yuv-luma.html#v4l2-pix-fmt-grey), [YUV24](https://docs.kernel.org/userspace-api/media/v4l/pixfmt-packed-yuv.html#v4l2-pix-fmt-yuv24), [NV12](https://docs.kernel.org/userspace-api/media/v4l/pixfmt-yuv-planar.html#v4l2-pix-fmt-nv12), [NV21](https://docs.kernel.org/userspace-api/media/v4l/pixfmt-yuv-planar.html#v4l2-pix-fmt-nv21), [YU12 and YV12](https://docs.kernel.org/userspace-api/media/v4l/pixfmt-yuv-planar.html#v4l2-pix-fmt-yuv420), [JPEG](https://docs.kernel.org/userspace-api/media/v4l/pixfmt-compressed.html#v4l2-pix-fmt-jpeg), [H264](https://docs.kernel.org/userspace-api/media/v4l/pixfmt-compressed.html#v4l2-pix-fmt-h264) and [HEVC](https://docs.kernel.org/userspace-api/media/v4l/pixfmt-compressed.html#v4l2-pix-fmt-hevc).



## MAKE_FOURCC_CODE macro

The macro makes a FOURCC code from its four characters, for example to compare the pixel format of another program with the formats of the library. It is declared in the **Frame.h** file. The result has the type **uint32_t**. Example:

```cpp
const uint32_t code{MAKE_FOURCC_CODE('N', 'V', '1', '2')};
if (code == static_cast<uint32_t>(rapidpixel::Fourcc::NV12))
{
    std::cout << "NV12" << std::endl;
}
```

Console output:

```bash
NV12
```



# Build and connect to your project



## Build stand alone

The repository has no sub-repositories and no dependencies. The commands to build the library, the test application and the example:

```bash
cd Frame
mkdir build
cd build
cmake ..
cmake --build . --config Release
```

The applications **FrameTest** and **FrameExample** are in the folder **bin** of the build folder (in the folder **bin/Release** with the Visual Studio generator).



## CMake options

**Table 5** - CMake options of the repository. **${PARENT}** is the prefix which the top-level project sets (empty if **Frame** is the top-level project).

| Option                              | Default                                           | Description                                                  |
| ----------------------------------- | ------------------------------------------------- | ------------------------------------------------------------ |
| ${PARENT}_FRAME                     | ON                                                | Build the library.                                           |
| ${PARENT}_FRAME_TEST                | ON (stand alone), OFF (included in other project) | Build the test application.                                  |
| ${PARENT}_FRAME_EXAMPLE             | ON (stand alone), OFF (included in other project) | Build the example.                                           |
| ${PARENT}_FRAME_FUZZ                | OFF                                               | Build the fuzz target of the **deserialize(...)** method. With another compiler than Clang on Linux CMake stops with an error. The option is set on the command line. |
| ${PARENT}_SUBMODULE_CACHE_OVERWRITE | ON                                                | Forced rewriting of the options above, except the option of the fuzz targets, in the CMake cache. The top-level project sets it to OFF when it includes **Frame**. |
| CMAKE_BUILD_TYPE                    | Release (if not specified)                        | Build type.                                                  |



## Connect to your project

The library is connected to a CMake project as source code. For example, your repository has the structure:

```bash
CMakeLists.txt
src
    CMakeLists.txt
    yourLib.h
    yourLib.cpp
```

Create the folder **3rdparty** in your repository and copy the folder of the library **Frame** there (for example from the folder **modules** of the RapidPixel SDK). The structure of your repository with the library:

```bash
CMakeLists.txt
src
    CMakeLists.txt
    yourLib.h
    yourLib.cpp
3rdparty
    Frame
```

Create the file **CMakeLists.txt** in the folder **3rdparty**:

```cmake
cmake_minimum_required(VERSION 3.13)

################################################################################
## 3RD-PARTY
## dependencies for the project
################################################################################
project(3rdparty LANGUAGES CXX)

################################################################################
## SETTINGS
## basic 3rd-party settings before use
################################################################################
# To inherit the top-level architecture when the project is used as a submodule.
SET(PARENT ${PARENT}_YOUR_PROJECT_3RDPARTY)
# Disable self-overwriting of parameters inside included subdirectories.
SET(${PARENT}_SUBMODULE_CACHE_OVERWRITE OFF CACHE BOOL "" FORCE)

################################################################################
## CONFIGURATION
## 3rd-party submodules configuration
################################################################################
SET(${PARENT}_SUBMODULE_FRAME                           ON  CACHE BOOL "" FORCE)
if (${PARENT}_SUBMODULE_FRAME)
    SET(${PARENT}_FRAME                                 ON  CACHE BOOL "" FORCE)
    SET(${PARENT}_FRAME_TEST                            OFF CACHE BOOL "" FORCE)
    SET(${PARENT}_FRAME_EXAMPLE                         OFF CACHE BOOL "" FORCE)
endif()

################################################################################
## INCLUDING SUBDIRECTORIES
## Adding subdirectories according to the 3rd-party configuration
################################################################################
if (${PARENT}_SUBMODULE_FRAME)
    add_subdirectory(Frame)
endif()
```

The file **3rdparty/CMakeLists.txt** adds the folder **Frame** to your project and switches the test application and the example off. The structure of your repository:

```bash
CMakeLists.txt
src
    CMakeLists.txt
    yourLib.h
    yourLib.cpp
3rdparty
    CMakeLists.txt
    Frame
```

Add the folder **3rdparty** at the end of the main **CMakeLists.txt** file of your repository:

```cmake
add_subdirectory(3rdparty)
```

Link the library in the file **src/CMakeLists.txt** of your repository:

```cmake
target_link_libraries(${PROJECT_NAME} Frame)
```



# Portability

The serialized data has the same bytes on every computer: the **serialize(...)** and **deserialize(...)** methods do not depend on the byte order of the processor. The library has no code for particular instruction sets.



# Example

The example makes a frame, copies and clones it, and writes it into a buffer and reads it from the buffer. The file **example/main.cpp**:

```cpp
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <vector>
#include "Frame.h"



namespace
{
/// Width of the frame in the example, pixels.
constexpr int32_t FRAME_WIDTH{640};
/// Height of the frame in the example, pixels.
constexpr int32_t FRAME_HEIGHT{480};
/// ID of the frame in the example.
constexpr int32_t FRAME_ID{10};
/// Brightness of all pixels of the frame in the example.
constexpr uint8_t BRIGHTNESS{128U};
/// Position of the first pixel in the data of a frame.
constexpr size_t FIRST_PIXEL{0U};
/// Size of the header of the serialized data, bytes.
constexpr size_t HEADER_SIZE{26U};



/// Print the attributes of a frame.
void printFrame(const char* name, const rapidpixel::Frame& frame)
{
    std::cout << name << ": " << frame.width << "x" << frame.height
              << ", data size " << frame.size << " bytes, frame ID "
              << frame.frameId << std::endl;
}



/// Run the example. Returns true if all calls of the library succeeded.
[[nodiscard]] bool runExample()
{
    std::cout << "Frame v" << rapidpixel::Frame::getVersion() << std::endl;

    // A new frame with memory for the pixels. All bytes are 0.
    using rapidpixel::Fourcc;
    rapidpixel::Frame frame{FRAME_WIDTH, FRAME_HEIGHT, Fourcc::GRAY};
    if (frame.data == nullptr)
    {
        std::cerr << "The frame is empty" << std::endl;
        return false;
    }
    frame.frameId = FRAME_ID;
    printFrame("Frame", frame);

    // A copy has memory of its own: it does not change with the frame.
    const rapidpixel::Frame copy{frame};

    // A clone uses the memory of the frame.
    rapidpixel::Frame clone{};
    frame.cloneTo(clone);

    // Write the pixels: the size field is the number of the bytes.
    const size_t dataSize{static_cast<size_t>(frame.size)};
    for (size_t i{0U}; i < dataSize; ++i)
    {
        frame.data[i] = BRIGHTNESS;
    }
    std::cout << "First pixel of the copy: "
              << static_cast<uint32_t>(copy.data[FIRST_PIXEL])
              << ", of the clone: "
              << static_cast<uint32_t>(clone.data[FIRST_PIXEL]) << std::endl;

    // Serialize the frame. The buffer needs 26 bytes more than the data.
    std::vector<uint8_t> buffer(dataSize + HEADER_SIZE);
    int32_t serializedSize{0};
    frame.serialize(buffer.data(), serializedSize);
    std::cout << "Serialized data size: " << serializedSize << " bytes"
              << std::endl;

    // Deserialize the frame into another object.
    rapidpixel::Frame deserialized{};
    if (!deserialized.deserialize(buffer.data(), serializedSize))
    {
        std::cerr << "Can't deserialize the frame" << std::endl;
        return false;
    }
    printFrame("Deserialized frame", deserialized);
    std::cout << "The frames are "
              << ((frame == deserialized) ? "equal" : "different")
              << std::endl;

    // Data which is not valid is rejected.
    buffer.front() = 0U;
    if (deserialized.deserialize(buffer.data(), serializedSize))
    {
        std::cerr << "Not valid data was accepted" << std::endl;
        return false;
    }

    return true;
}



/// Run the application and report an exception. Returns true if the example
/// finished without an error.
[[nodiscard]] bool run()
{
    bool result{false};
    try
    {
        result = runExample();
    }
    catch (const std::exception& error)
    {
        std::cerr << "Exception: " << error.what() << std::endl;
    }
    return result;
}
}



int main()
{
    // No exception leaves main(): an error is reported by the exit code.
    try
    {
        return run() ? 0 : 1;
    }
    catch (...)
    {
        return 1;
    }
}
```

Console output:

```bash
Frame v5.2.0
Frame: 640x480, data size 307200 bytes, frame ID 10
First pixel of the copy: 0, of the clone: 128
Serialized data size: 307226 bytes
Deserialized frame: 640x480, data size 307200 bytes, frame ID 10
The frames are equal
```
