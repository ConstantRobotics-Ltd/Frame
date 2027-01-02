#ifndef RAPIDPIXEL_FRAME_H
#define RAPIDPIXEL_FRAME_H
// The headers <cstring> and <memory> are not used in this file. They stay for
// the programs which include only this file and use them.
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>



/**
 * @brief Make a FOURCC code from its four characters.
 *
 * The first character is the least significant byte of the code. The result
 * has the type uint32_t.
 */
#define MAKE_FOURCC_CODE(a, b, c, d) \
    (static_cast<uint32_t>(std::char_traits<char>::to_int_type(a)) | \
     (static_cast<uint32_t>(std::char_traits<char>::to_int_type(b)) << 8U) | \
     (static_cast<uint32_t>(std::char_traits<char>::to_int_type(c)) << 16U) | \
     (static_cast<uint32_t>(std::char_traits<char>::to_int_type(d)) << 24U))



namespace rapidpixel
{
/**
 * @brief Pixel formats of a frame.
 *
 * The value of a format is its FOURCC code: the codes of four characters, the
 * first character is the least significant byte. The comment of each format
 * names the characters.
 */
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



/**
 * @brief Video frame: the attributes of the frame and a pointer to its data.
 *
 * Owner of the data: a frame owns the memory which the class allocated (the
 * constructor with parameters, the copy constructor, the assignment operator
 * and deserialize(...)). The memory is released by release() and by the
 * destructor. A clone (see cloneTo(...)) and a frame whose data pointer was
 * set by the user do not own their data: the data must stay valid as long as
 * the frame uses it. The data pointer of a frame which owns memory must not
 * be replaced: release() is called first.
 *
 * Size of the memory: the class allocates max(size, size of the pixel format)
 * bytes. The bytes behind the copied data are 0. The size of the pixel format
 * is width * height * 3 (RGB24, BGR24, YUV24), width * (height + height / 2)
 * (NV12, NV21, YU12, YV12), width * height * 2 (YUYV, UYVY), width * height
 * (GRAY) or width * height * 4 (JPEG, H264, HEVC: enough for the compressed
 * data, but a JPEG image of a very small frame can be larger). A frame whose
 * data size does not fit in int32_t is not supported.
 *
 * @note The class is not thread-safe: an object must not be accessed from
 * several threads at the same time without external synchronization. This
 * includes the data which several frames use (clones). The methods do not
 * wait.
 */
class Frame
{
public:

    /**
     * @brief Default constructor: makes an empty frame without data, whose
     * width, height, data size and IDs are 0.
     */
    Frame() = default;

    /**
     * @brief Constructor with parameters.
     *
     * The constructor allocates the memory for the width, the height and the
     * pixel format and fills it with zeros. If data is given it is copied to
     * the beginning of the memory. A frame is empty if the parameters are not
     * valid: an unknown pixel format, a negative width or height, or a data
     * size which does not fit in int32_t. A frame with the width or the height
     * 0 is empty too. The constructor throws std::bad_alloc if the memory
     * cannot be allocated.
     *
     * @param frameWidth Width of the frame, pixels.
     * @param frameHeight Height of the frame, pixels.
     * @param pixelFormat Pixel format of the data.
     * @param dataSize Size of the data to copy, bytes. The data is not copied
     * if the size is negative or larger than the memory of the frame.
     * @param frameData Pointer to the data to copy. If nullptr nothing is
     * copied, and the data size of the frame is the size of the pixel format.
     * If the data is copied, dataSize is the data size of the frame. The
     * pointer is used only during the call.
     */
    Frame(
            int32_t frameWidth, int32_t frameHeight, Fourcc pixelFormat,
            int32_t dataSize = 0, uint8_t* frameData = nullptr);

    /**
     * @brief Destructor.
     *
     * Releases the memory which the frame owns.
     */
    ~Frame();

    /**
     * @brief Copy constructor.
     *
     * The new frame gets memory of its own with a copy of the data. The
     * constructor throws std::bad_alloc if the memory cannot be allocated.
     *
     * @param src Frame to copy.
     */
    Frame(Frame& src);

    /**
     * @brief Assignment operator: copies the attributes and the data.
     *
     * If this frame has data, the same width, height and pixel format as the
     * source, and its data size is not smaller than the data size of the
     * source, the data is copied into the memory which this frame uses. This
     * applies also to a frame which does not own the memory: if this frame is
     * a clone, the data of the original frame changes. Otherwise new memory is
     * allocated. The data of the source can be a part of the memory of this
     * frame. The operator throws std::bad_alloc if the memory cannot be
     * allocated: this frame is not changed in this case.
     *
     * @param src Frame to copy.
     * @return Reference to this frame.
     */
    Frame& operator=(const Frame& src) &;

    /**
     * @brief Get the version of the library.
     * @return String of the version: "Major.Minor.Patch".
     */
    [[nodiscard]] static std::string getVersion();

    /**
     * @brief Make a clone: the attributes and the pointer to the data are
     * copied, the data is not copied.
     *
     * The memory which the output frame owned before is released. The clone
     * does not own the data: the pointer is valid until this frame releases
     * its memory or gets new memory.
     *
     * @param dst Output frame.
     */
    void cloneTo(Frame& dst);

    /**
     * @brief Release the memory and make the frame empty.
     *
     * The width, the height, the data size and the IDs are 0 after the call,
     * the pixel format stays. The data of a frame which does not own its data
     * is not released: only the pointer is set to nullptr.
     */
    void release() noexcept;

    /**
     * @brief Serialize the frame.
     *
     * The serialized data has a header of 26 bytes and the data of the frame.
     * The header has 2 bytes of the version of the format (5 and 0) and the
     * width, the height, the FOURCC code, the data size, the frame ID and the
     * source ID as 4 bytes each, the least significant byte first. A frame
     * without data has the data size 0 in the header.
     *
     * @param serializedData Pointer to the output buffer. The method cannot
     * check its size: the buffer must have at least 26 bytes more than the
     * data size of the frame and must not overlap the data of the frame. The
     * pointer is used only during the call.
     * @param serializedSize Size of the serialized data, bytes. It is 0 if the
     * frame is not serialized: the pointer is nullptr, or the size does not
     * fit in int32_t.
     */
    void serialize(uint8_t* serializedData, int32_t& serializedSize) const;

    /**
     * @brief Deserialize a frame which serialize(...) wrote.
     *
     * The method checks the version of the format, the pixel format, the width,
     * the height and the data size before it changes the frame. The memory is
     * used again or allocated as the assignment operator does. The serialized
     * data can be a part of the memory of this frame. A frame which needs more
     * than 268435456 bytes of memory must have at least one byte of data for
     * every 1024 bytes of the memory.
     *
     * @param serializedData Pointer to the serialized data. The method does
     * not change the data. The pointer is used only during the call.
     * @param serializedSize Size of the serialized data, bytes.
     * @return TRUE if the frame is deserialized or FALSE if not (the data is
     * not valid or the memory cannot be allocated). If FALSE is returned the
     * frame is not changed.
     */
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

private:

    /**
     * @brief Copy the attributes of a frame and data into this frame.
     *
     * See the assignment operator.
     *
     * @param src Frame with the attributes. It must be another object.
     * @param srcData Data of the data size of src. If nullptr the memory of
     * this frame is not changed, and new memory is filled with zeros.
     */
    void copyFrame(const Frame& src, const uint8_t* srcData);

    /// Memory which the frame owns. It is empty if the frame does not own its
    /// data.
    std::vector<uint8_t> m_memory{};
};



/**
 * @brief Check if two frames are equal.
 *
 * The data of frames with the data size 0 or with a negative data size is not
 * compared.
 *
 * @param left First frame.
 * @param right Second frame.
 * @return TRUE if all attributes and all bytes of the data are equal or FALSE
 * if not.
 */
bool operator==(const Frame& left, const Frame& right);



/**
 * @brief Check if two frames are different.
 * @param left First frame.
 * @param right Second frame.
 * @return TRUE if an attribute or a byte of the data is different or FALSE if
 * the frames are equal.
 */
bool operator!=(const Frame& left, const Frame& right);
}



// Compatibility: all names of namespace rapidpixel are also available in
// namespace cr::video.
namespace cr
{
namespace video
{
using namespace ::rapidpixel;
}
}

#endif
