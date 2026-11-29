#pragma once

namespace core::memory_allocator {
    template<typename DataRefType = uint32_t>
    struct MemoryAllocatorStaticHeader {
        DataRefType prev;
        DataRefType next;
        DataRefType len;
        bool allocated;
    };

    template<size_t Len, typename DataRefType = uint32_t>
    class MemoryAllocatorStatic {
        using Header = MemoryAllocatorStaticHeader<DataRefType>;

        // the first block is after a reserved space, so the reference 0 isn't the reference of a block and can be used
        // as the null reference
        static constexpr size_t FIRST_BLOCK = sizeof(Header);

        byte data[FIRST_BLOCK + sizeof(Header) + Len]{};
        static_assert(
            sizeof(data) <= (1ull << (sizeof(DataRefType) << 3)) && "DataRefType max size smaller than Len with header"
        );

      public:
        MemoryAllocatorStatic() {
            Header& header{ *(Header*)&data[FIRST_BLOCK] };
            header.prev = 0;
            header.next = 0;
            header.len = Len;
            header.allocated = false;
        }
        void* DataByRef(DataRefType ref) { return &data[ref]; }

      private:
        Header* HeaderByRef(DataRefType ref) { return (Header*)DataByRef(ref); }

      public:
        DataRefType RefByData(void* ptr) { return (DataRefType)((byte*)ptr - (byte*)&data[0]); }
        DataRefType AllocRef(size_t len) {
            Header* header{ HeaderByRef((DataRefType)FIRST_BLOCK) };

            while (header->allocated || header->len < len) {
                if (!header->next)
                    throw std::runtime_error("Not enough data in the allocator");
                header = HeaderByRef(header->next);
            }

            header->allocated = true;
            void* ptr = header + 1;

            if (len + sizeof(Header) < header->len) {
                // we can create a block after this block
                Header* next = (Header*)((byte*)ptr + len);

                next->prev = RefByData(header);
                next->next = header->next;
                next->len = (DataRefType)(header->len - len - sizeof(Header));
                next->allocated = false;
                if (header->next) {
                    // the block after the new block now follows it
                    HeaderByRef(header->next)->prev = RefByData(next);
                }
                header->next = RefByData(next);
                header->len = (DataRefType)len;
            }
            return RefByData(ptr);
        }

        void* Alloc(size_t len) { return DataByRef(AllocRef(len)); }

        template<typename T = void>
        T* Alloc(size_t len) {
            return (T*)DataByRef(AllocRef(sizeof(T) * len));
        }

        void FreeRef(DataRefType ref) {
            Header& header{ *((HeaderByRef(ref)) - 1) };
            header.allocated = false;
            if (header.next) {
                Header* nh{ HeaderByRef(header.next) };
                // the next isn't allocated, we can merge the 2 blocks
                if (!nh->allocated) {
                    if (nh->next) {
                        HeaderByRef(nh->next)->prev = RefByData(&header);
                    }
                    // the header of the next block is now part of the block
                    header.len = (DataRefType)(header.len + nh->len + sizeof(Header));
                    header.next = nh->next;
                }
            }
            if (header.prev) {
                Header* ph{ HeaderByRef(header.prev) };
                if (!ph->allocated) {
                    // we can remove this block
                    if (header.next) {
                        HeaderByRef(header.next)->prev = header.prev;
                    }
                    ph->next = header.next;
                    ph->len = (DataRefType)(ph->len + header.len + sizeof(Header));
                }
            }
        }
        void Free(void* ptr) { FreeRef(RefByData(ptr)); }

        const char* Alloc(const std::string& str) {
            char* cstr = Alloc<char>(str.length() + 1);
            std::memcpy(cstr, str.c_str(), str.length() + 1);
            return cstr;
        }
    };

} // namespace core::memory_allocator
