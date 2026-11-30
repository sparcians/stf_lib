#ifndef __STF_IFSTREAM_HPP__
#define __STF_IFSTREAM_HPP__

#include <array>
#include <cstring>
#include <memory>
#include <type_traits>
#include <vector>

#include "stf_enum_utils.hpp"
#include "stf_fstream.hpp"
#include "stf_factory_decl.hpp"
#include "stf_packed_container.hpp"
#include "stf_protocol_fields.hpp"
#include "stf_vector_view.hpp"
#include "type_utils.hpp"

namespace stf {
    class STFBaseObject;

    /**
     * \class STFIFstream
     *
     * Base class that supports reading STFRecords from a file
     */
    class STFIFstream : public STFFstream {
        protected:
            size_t trace_start_ = 0; /**< Trace file offset pointing to the first record */
            uint64_t initial_pc_ = 0; /**< Initial PC in the trace */

            /**
             * Virtual method that reads arbitrary buffers from a file
             * Can be overridden for e.g. transparent decompression
             * \param data Buffer for data to be read
             * \param size Size of a single element in data
             * \param num Number of elements in data
             */
            virtual inline size_t fread_(void* data, const size_t size, const size_t num) {
                stf_assert(stream_, "Tried to read from an unopened STFIFstream");
                return fread(data, size, num, stream_);
            }

            /**
             * Reads a single uint8_t from the decompression buffer.
             *
             * \param data Buffer to read data into
             */
            virtual inline size_t fread_u8_(void* data) {
                return STFIFstream::fread_(data, sizeof(uint8_t), 1);
            }

            /**
             * Reads a single uint16_t from the decompression buffer.
             *
             * \param data Buffer to read data into
             */
            virtual inline size_t fread_u16_(void* data) {
                return STFIFstream::fread_u16_(data, 1);
            }

            /**
             * Reads multiple uint16_t's from the decompression buffer.
             *
             * \param data Buffer to read data into
             * \param num Number of elements to read
             */
            virtual inline size_t fread_u16_(void* data, const size_t num) {
                return STFIFstream::fread_(data, sizeof(uint16_t), num);
            }

            /**
             * Reads a single uint32_t from the decompression buffer.
             *
             * \param data Buffer to read data into
             */
            virtual inline size_t fread_u32_(void* data) {
                return STFIFstream::fread_u32_(data, 1);
            }

            /**
             * Reads multiple uint32_t's from the decompression buffer.
             *
             * \param data Buffer to read data into
             * \param num Number of elements to read
             */
            virtual inline size_t fread_u32_(void* data, const size_t num) {
                return STFIFstream::fread_(data, sizeof(uint32_t), num);
            }

            /**
             * Reads a single uint64_t from the decompression buffer.
             *
             * \param data Buffer to read data into
             */
            virtual inline size_t fread_u64_(void* data) {
                return STFIFstream::fread_u64_(data, 1);
            }

            /**
             * Reads multiple uint64_t's from the decompression buffer.
             *
             * \param data Buffer to read data into
             * \param num Number of elements to read
             */
            virtual inline size_t fread_u64_(void* data, const size_t num) {
                return STFIFstream::fread_(data, sizeof(uint64_t), num);
            }

            /**
             * Reads a PackedContainerView by allocating and copying into a buffer of the correct size.
             *
             * \param data PackedContainerView to read data into
             * \param size Size of the PackedContainer pointed to by data
             */
            virtual inline size_t freadPackedContainer_(PackedContainerViewBase& data, const size_t size) {
                data.allocateView();
                return STFIFstream::fread_(data.get(), size, 1);
            }

            /**
             * Virtual method that indicates whether we have reached the end of the stream
             */
            virtual inline bool feof_() const {
                return feof(stream_);
            }

            /**
             * Checks whether the file stream is still valid
             */
            inline void checkStream_() const {
                // ferror() is somewhat expensive, so check the value of errno first
                if(STF_EXPECT_FALSE(errno != 0)) {
                    // Get and print the error
                    if (const int e = ferror(stream_)) {
                        stf_throw("Error reading file " << e);
                    }
                }
                // Check for EOF condition
                if (STF_EXPECT_FALSE(feof_())) {
                    throw stf::EOFException();
                }
            }

            /**
             * Reads data into an arbitrary pointer
             * \param data Buffer to read into
             * \param size Number of elements to read
             */
            template<typename T>
            inline void readIntoPtr_(T* data, const size_t size) {
                if constexpr(sizeof(T) == sizeof(uint16_t)) {
                    fread_u16_(data, size);
                }
                else if constexpr(sizeof(T) == sizeof(uint32_t)) {
                    fread_u32_(data, size);
                }
                else if constexpr(sizeof(T) == sizeof(uint64_t)) {
                    fread_u64_(data, size);
                }
                else {
                    fread_(data, sizeof(T), size);
                }
            }

            /**
             * Reads a single data element into an arbitrary pointer
             * \param data Buffer to read into
             */
            template<typename T>
            inline void readIntoPtr_(T* data) {
                if constexpr(sizeof(T) == sizeof(uint8_t)) {
                    fread_u8_(data);
                }
                else if constexpr(sizeof(T) == sizeof(uint16_t)) {
                    fread_u16_(data);
                }
                else if constexpr(sizeof(T) == sizeof(uint32_t)) {
                    fread_u32_(data);
                }
                else if constexpr(sizeof(T) == sizeof(uint64_t)) {
                    fread_u64_(data);
                }
                // Check if T is an even multiple of a uint64_t
                else if constexpr(sizeof(T) % sizeof(uint64_t) == 0) {
                    fread_u64_(data, sizeof(T) / sizeof(uint64_t));
                }
                // Check if T is an even multiple of a uint32_t
                else if constexpr(sizeof(T) % sizeof(uint32_t) == 0) {
                    fread_u32_(data, sizeof(T) / sizeof(uint32_t));
                }

                // Check if T is an even multiple of a uint16_t
                else if constexpr(sizeof(T) % sizeof(uint16_t) == 0) {
                    fread_u16_(data, sizeof(T) / sizeof(uint16_t));
                }
                // T is an unusual size, so just do a byte-by-byte copy
                else {
                    readIntoPtr_(data, 1);
                }
            }

            /**
             * Reads an enum value
             */
            template<typename T>
            inline std::enable_if_t<std::is_enum_v<T>, T> read_() {
                return static_cast<T>(read_<enums::int_t<T>>());
            }

            /**
             * Reads an arithmetic value
             */
            template<typename T>
            inline std::enable_if_t<std::is_arithmetic_v<T>, T> read_() {
                T val = 0;
                readIntoPtr_(&val);
                return val;
            }

            /**
             * Reads an arithmetic or enum data type from an STFIFstream
             * \param data Value is read into this variable
             */
            template<typename T>
            inline std::enable_if_t<type_utils::is_arithmetic_or_enum_v<T>, STFIFstream&> operator>>(T& data) {
                data = read_<T>();
                return *this;
            }

            /**
             * Reads a trivially-copyable data type from an STFIFstream
             * \param data Value is read into this variable
             */
            template<typename T>
            inline std::enable_if_t<std::conjunction_v<std::negation<type_utils::is_arithmetic_or_enum<T>>,
                                                       std::is_trivially_copyable<T>>,
                                    STFIFstream&>
            operator>>(T& data) {
                readIntoPtr_(&data);
                return *this;
            }

            /**
             * Reads a PackedContainerView from an STFIFstream
             * \param data Value is read into this variable
             */
            template<typename ... Ts>
            inline STFIFstream& operator>>(PackedContainerView<Ts...>& data) {
                freadPackedContainer_(data, PackedContainerView<Ts...>::size());
                return *this;
            }

            /**
             * Reads an object pointed to by a shared_ptr from an STFIFstream
             * \param data Value is read into this variable
             */
            template<typename T>
            inline STFIFstream& operator>>(std::shared_ptr<T>& data) {
                return operator>>(*data);
            }

            /**
             * Reads an std::array from an STFIFstream
             * \param data Array is read into this variable
             */
            template<typename T, std::size_t N>
            inline STFIFstream& operator>>(std::array<T, N>& data) {
                readIntoPtr_(data.data(), N);
                return *this;
            }

            /**
             * Reads an std::vector from an STFIFstream
             * \attention The vector must already be sized to fit the incoming data!
             * Use SerializableVector to handle this automatically.
             * \param data Vector is read into this variable
             */
            template<typename T, typename Allocator>
            inline STFIFstream& operator>>(std::vector<T, Allocator>& data) {
                readIntoPtr_(data.data(), data.size());
                return *this;
            }

            /**
             * Reads a boost::container::small_vector from an STFIFstream
             * \attention The vector must already be sized to fit the incoming data!
             * Use SerializableVector to handle this automatically.
             * \param data Vector is read into this variable
             */
            template<typename T, size_t N, typename Allocator>
            inline STFIFstream& operator>>(boost::container::small_vector<T, N, Allocator>& data) {
                readIntoPtr_(data.data(), data.size());
                return *this;
            }

            /**
             * Reads a VectorView from an STFIFstream
             * \attention The vector must already be sized to fit the incoming data!
             * Use SerializableVector to handle this automatically.
             * \param data Vector is read into this variable
             */
            template<typename T>
            inline STFIFstream& operator>>(VectorView<T>& data) {
                readIntoPtr_(data.data(), data.size());
                return *this;
            }

            /**
             * Reads a VectorView from an STFIFstream
             * \attention The vector must already be sized to fit the incoming data!
             * Use SerializableVector to handle this automatically.
             * \param data Vector is read into this variable
             */
            template<typename T>
            inline STFIFstream& operator>>(VectorView<T>&& data) {
                readIntoPtr_(data.data(), data.size());
                return *this;
            }

            /**
             * Reads an std::string from an STFIFstream
             * \attention The string must already be sized to fit the incoming data!
             * Use SerializableString to handle this automatically.
             * \param data String is read into this variable
             */
            // cppcheck-suppress constParameterReference
            inline STFIFstream& operator>>(std::string& data) {
                readIntoPtr_(data.data(), data.size());
                return *this;
            }

            /**
             * Reads a ProtocolField from an STFIFstream
             * \param data ProtocolField is read into this variable
             */
            template<typename FieldType, typename DataType, ProtocolFieldFormatter<DataType> Formatter>
            inline STFIFstream& operator>>(ProtocolField<FieldType, DataType, Formatter>& data) {
                return *this >> data.getData_();
            }

        public:
            /**
             * Opens a file with an external process
             * \param cmd Command to run
             * \param filename Filename to run the command on
             */
            inline void openWithProcess(const std::string_view cmd, const std::string_view filename) { // cppcheck-suppress passedByValue
                STFFstream::openWithProcess(cmd, filename, "r");
            }

            /**
             * Opens a file
             * \param filename Filename to open
             */
            virtual void open(const std::string_view filename) { // cppcheck-suppress passedByValue
                STFFstream::open(filename, "rb");
            }

            friend class STFBaseObject;
            template<typename ObjectType>
            friend class Factory;

            template<typename T, typename SerializedSizeT>
            friend class SerializableContainer;

            template<typename T, typename SerializedSizeT>
            friend class SerializablePackedBitVector;

            template<typename FieldType, typename DataType, ProtocolFieldFormatter<DataType> Formatter>
            friend class ProtocolField;

            /**
             * Reads an STFObject
             * \param ptr Record is read into this pointer
             */
            template<typename T, typename Deleter>
            inline STFIFstream& operator>>(std::unique_ptr<T, Deleter>& ptr) {
                static_assert(std::is_base_of_v<STFBaseObject, T>,
                              "Must be derived from STFBaseObject");
                try {
                    ptr = T::factory_type::construct(*this);
                }
                catch(const InvalidDescriptorException&) {
                    // Check to see if the invalid descriptor was because the file ended - if it was we'll raise a new exception
                    checkStream_();
                    // Otherwise, re-raise the current exception
                    throw;
                }
                return *this;
            }

            /**
             * Reads an STFObject that we already know the ID for. Used primarily for reading ProtocolData objects.
             * \param object_id Pre-defined ID value of object
             * \param ptr Record is read into this pointer
             */
            template<typename EnumT, typename T, typename Deleter>
            inline void readFromId(const EnumT object_id, std::unique_ptr<T, Deleter>& ptr) {
                static_assert(std::is_base_of_v<STFBaseObject, T>,
                              "Must be derived from STFBaseObject");
                try {
                    // We already got the protocol ID when we read the trace header
                    ptr = T::factory_type::construct(*this, object_id);
                }
                catch(const InvalidDescriptorException&) {
                    // Check to see if the invalid descriptor was because the file ended - if it was we'll raise a new exception
                    checkStream_();
                    // Otherwise, re-raise the current exception
                    throw;
                }
            }

            /**
             * Skips the stream forward by the given number of marker records
             * \param num_marker_records Number of marker records to skip
             */
            virtual void seek(size_t num_marker_records);

            /**
             * Seeks forward from an offset by the given number of marker records
             * \param offset Offset to seek from
             * \param num_markers_at_offset Number of marker records present in the trace up to offset
             * \param num_markers_to_seek Number of marker records to skip
             */
            virtual void seekFromOffset(const size_t offset, const size_t num_markers_at_offset, const size_t num_markers_to_seek);

            /**
             * Rewinds the trace to the beginning
             */
            virtual void rewind();

            /**
             * Gets the current offset within the trace
             */
            virtual size_t tell() const;

            /**
             * Sets the position of the first marker record in the trace to the current offset
             */
            virtual void setTraceStart();

            /**
             * Sets the initial PC in the trace
             */
            virtual void setInitialPC(const uint64_t initial_pc) { initial_pc_ = initial_pc; }
    };
} // end namespace stf

#endif
