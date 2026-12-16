// SPDX-License-Identifier: GPL-3.0-or-later
// Standalone: compile with the generated legacy headers, WIN32, NDEBUG and
// YR_MODERN_BUILD; link kernel32.lib and ole32.lib. Run the same check on Win32 and x64.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>

#include "always.h"
#include "nodes.h"
#include "priority.h"
#ifdef _WIN64
#include <objbase.h>
#endif

namespace {

void Check(bool condition, const char* message)
{
    if (!condition) {
        std::fprintf(stderr, "priority queue: %s\n", message);
        std::exit(1);
    }
}

struct Node {
    int Element;
    float Score;
    bool operator<(const Node& other) const { return double(Score) < double(other.Score); }
};

// Freeze the original queue's tie behavior: insertion stops at an equal parent,
// heapify keeps the root on a tie and prefers the left child on equal children.
void CheckTiesAndCapacity()
{
    Node nodes[] = {{0, 2}, {1, 1}, {2, 1}, {3, 3}, {4, 1}, {5, 2}};
    PriorityQueueClass<Node> queue(7);
    Check(queue.Extract_Min() == nullptr, "empty extract");
    Check(queue.Replace_Root(nodes[0]) == &nodes[0] && queue.Count() == 0, "empty replacement");
    for (auto& node : nodes) Check(queue.Insert(node), "insert up to legacy size - 1 capacity");
    Check(!queue.Insert(nodes[0]) && queue.Count() == 6, "legacy capacity boundary");
    const int expected[] = {1, 4, 2, 5, 0, 3};
    for (int id : expected) Check(queue.Extract_Min() == &nodes[id], "legacy tied extraction order");
    Check(queue.Count() == 0 && queue.Extract_Min() == nullptr, "drained queue");

    queue.Insert(nodes[1]);
    queue.Insert(nodes[0]);
    queue.Insert(nodes[2]);
    Node smaller{6, 0};
    Check(queue.Replace_Root(smaller) == &smaller && queue.Count() == 3, "smaller replacement stays out");
    Check(queue.Replace_Root(nodes[4]) == &nodes[1], "equal replacement enters queue");
    Check(queue.Extract_Min() == &nodes[4], "equal replacement remains root");
    Check(queue.Extract_Min() == &nodes[2] && queue.Extract_Min() == &nodes[0], "replacement preserves ties");

    // Remove by Element, rather than by pointer identity or by priority.
    CellNode cells[3];
    PriorityQueueClass<CellNode> cell_queue(4);
    for (int i = 0; i < 3; ++i) {
        cells[i].Element = Cell(i + 4, i + 7);
        cells[i].Score = float(i);
        Check(cell_queue.Insert(cells[i]), "actual CellNode insert");
    }
    Cell same_cell(5, 8);
    CellNode match(same_cell);
    match.Score = -100;
    Check(cell_queue.Remove_Matching(match), "matching Cell identity at a different address and score");
    Check(cell_queue.Extract_Min() == &cells[0] && cell_queue.Extract_Min() == &cells[2], "CellNode removal order");
}

std::uint32_t Next(std::uint32_t& state)
{
    state = state * 1664525u + 1013904223u;
    return state;
}

// Cover both upward and downward repairs in Remove_Matching, root replacement,
// partial clears and full drains. Only node IDs enter the trace, never addresses.
std::vector<int> Trace(Node* nodes)
{
    PriorityQueueClass<Node> queue(128);
    std::vector<int> trace;
    std::uint32_t random = 0x43585131;
    for (int pass = 0; pass < 64; ++pass) {
        queue.Clear();
        int order[96];
        bool active[128] = {};
        for (int i = 0; i < 128; ++i) nodes[i] = {i, float(Next(random) % 17)};
        for (int i = 0; i < 96; ++i) order[i] = i;
        for (int i = 95; i > 0; --i) {
            const int j = Next(random) % (i + 1);
            const int temp = order[i]; order[i] = order[j]; order[j] = temp;
        }
        for (int i : order) {
            Check(queue.Insert(nodes[i]), "trace insert");
            active[i] = true;
        }
        for (int i = 0; i < 24; ++i) {
            const int id = Next(random) % 96;
            Node match{id, -1};
            Check(queue.Remove_Matching(match) == active[id], "remove matches element membership");
            active[id] = false;
        }
        for (int i = 96; i < 128; ++i) {
            Node* returned = queue.Replace_Root(nodes[i]);
            const int id = int(returned - nodes);
            Check(id >= 0 && id < 128, "replacement returns pool node");
            Check(id == i || active[id], "replacement returns queued minimum or input");
            for (int j = 0; j < 128; ++j) {
                if (active[j]) Check(returned->Score <= nodes[j].Score, "replacement is minimum");
            }
            trace.push_back(id);
            if (id != i) { active[id] = false; active[i] = true; }
        }
        float previous = -1;
        for (int i = 0; i < 17; ++i) {
            Node* node = queue.Extract_Min();
            Check(node != nullptr && active[node->Element] && node->Score >= previous, "partial drain order");
            previous = node->Score;
            active[node->Element] = false;
            trace.push_back(node->Element);
        }
        if ((pass & 1) == 0) {
            queue.Clear();
            Check(queue.Count() == 0 && queue.Extract_Min() == nullptr, "partial queue clear");
        } else {
            while (Node* node = queue.Extract_Min()) {
                Check(active[node->Element] && node->Score >= previous, "full drain order");
                previous = node->Score;
                active[node->Element] = false;
                trace.push_back(node->Element);
            }
            for (bool present : active) Check(!present, "full drain returns every remaining node");
        }
        // Clear an empty queue too, then repeat using the same heap allocation.
        queue.Clear();
        Check(queue.Insert(nodes[0]) && queue.Extract_Min() == &nodes[0], "reuse after clear");
    }
    return trace;
}

void CheckHierarchicalPool(AStarHierarchicalNode* nodes)
{
    PriorityQueueClass<AStarHierarchicalNode> queue(10);
    const float scores[] = {2, 1, 1, 3, 1, 2};
    for (int i = 0; i < 6; ++i) {
        nodes[i].ParentIndex = i ? int(&nodes[i - 1] - nodes) : -1;
        nodes[i].SubzoneID = i + 100;
        nodes[i].Depth = i;
        nodes[i].Score = scores[i];
        Check(queue.Insert(nodes[i]), "actual hierarchical node insert");
    }
    const int expected[] = {1, 4, 2, 5, 0, 3};
    for (int id : expected) {
        auto* node = queue.Extract_Min();
        Check(node == &nodes[id] && node->ParentIndex == id - 1
            && node->SubzoneID == id + 100 && node->Depth == id, "hierarchical indices and tied order");
    }
    queue.Clear();
    Check(queue.Insert(nodes[5]) && queue.Extract_Min() == &nodes[5], "hierarchical pool reuse");
}

#ifdef _WIN64
struct HighPools {
    void* first = nullptr;
    void* second = nullptr;
    HighPools()
    {
        // Deliberately give both pools identical low 32 bits, above 4 GiB.
        for (std::uintptr_t offset = 0; offset < 0x1000000; offset += 0x10000) {
            const auto address = UINT64_C(0x100000000) + offset;
            first = VirtualAlloc(reinterpret_cast<void*>(address), 0x10000,
                MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
            if (!first) continue;
            second = VirtualAlloc(reinterpret_cast<void*>(address + UINT64_C(0x100000000)),
                0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
            if (second) break;
            VirtualFree(first, 0, MEM_RELEASE);
            first = nullptr;
        }
        Check(first && second, "allocate two high pools with identical low 32 bits");
    }
    ~HighPools()
    {
        VirtualFree(first, 0, MEM_RELEASE);
        VirtualFree(second, 0, MEM_RELEASE);
    }
};

void CheckReloadedQueue(Node* nodes)
{
    nodes[0] = {0, 1};
    nodes[1] = {1, 2};
    nodes[2] = {2, 0};
    IStream* stream = nullptr;
    Check(SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)), "create heap input stream");
    // The file stores 32-bit counts followed by live indices in heap order.
    const int records[] = {3, 8, 2, 0, 1};
    ULONG written = 0;
    Check(stream->Write(records, sizeof(records), &written) == S_OK && written == sizeof(records),
        "write fixed-width heap records");
    const LARGE_INTEGER start{};
    Check(stream->Seek(start, STREAM_SEEK_SET, nullptr) == S_OK, "rewind heap records");
    PriorityQueueClass<Node> queue(8);
    const bool loaded = queue.Load(stream, nodes);
    stream->Release();
    Check(loaded && queue.Count() == 3, "load heap from fixed-width indices");
    Node match{0, -1};
    Check(queue.Remove_Matching(match) && queue.Extract_Min() == &nodes[2]
        && queue.Extract_Min() == &nodes[1], "remove and drain a reloaded high-address heap");
}

void CheckHeapRecords()
{
    Node nodes[132]{};
    PriorityQueueClass<Node> source(132), copy(132);
    IStream* stream = nullptr;
    Check(CreateStreamOnHGlobal(nullptr, TRUE, &stream) == S_OK, "create queue stream");
    auto rewind = [&] { Check(stream->Seek({}, STREAM_SEEK_SET, nullptr) == S_OK, "seek queue"); };
    auto reject = [&](int count, int capacity, int index) {
        const int fields[] = {count, capacity, index};
        rewind();
        Check(stream->Write(fields, sizeof(fields), nullptr) == S_OK, "write bad queue record");
        rewind();
        Check(!copy.Load(stream, nodes, 131) && !copy.Count(), "reject mismatched queue metadata or index");
    };
    reject(1, 130, 0);
    reject(-1, 132, 0);
    reject(1, 132, 131);
    reject(1, 132, -1);
    // Cross the transfer boundary with tied entries, preserving their exact slots.
    for (int i = 0; i != 131; ++i) Check(source.Insert(nodes[i]), "fill queue through final usable slot");
    rewind();
    Check(source.Save(stream, nodes), "write two batches");
    rewind();
    Check(copy.Load(stream, nodes, 131) && copy.Count() == 131, "retry after invalid records");
    for (int i = 0; i != 131; ++i) Check(&copy.Heap_Entry(i) == &nodes[i], "restore each tied slot");
    stream->Release();
}

void CheckHighAddresses(const std::vector<int>& expected)
{
    HighPools pools;
    auto* first = static_cast<Node*>(pools.first);
    auto* second = static_cast<Node*>(pools.second);
    for (int i = 0; i < 128; ++i) { new (first + i) Node; new (second + i) Node; }
    Check(reinterpret_cast<std::uintptr_t>(first) > UINT32_MAX
        && std::uint32_t(reinterpret_cast<std::uintptr_t>(first))
            == std::uint32_t(reinterpret_cast<std::uintptr_t>(second)), "high address aliases");
    Check(Trace(first) == expected && Trace(second) == expected, "relocated pools retain exact trace");

    // The accepted replacement can lie outside all previously inserted addresses.
    PriorityQueueClass<Node> queue(16);
    for (int pass = 0; pass < 2; ++pass) {
        queue.Clear();
        Node* inserted = pass ? second : first;
        Node* replacement = pass ? first : second;
        for (int i = 0; i < 7; ++i) {
            inserted[i] = {i, float(i)};
            Check(queue.Insert(inserted[i]), "high pool insert");
        }
        replacement[0] = {100, 2};
        Check(queue.Replace_Root(replacement[0]) == &inserted[0], "out of range replacement");
        Node match{1, -1};
        Check(queue.Remove_Matching(match), "remove after high pool replacement");
        bool found = false;
        while (Node* node = queue.Extract_Min()) found |= node == &replacement[0];
        Check(found, "full replacement address retained");
    }

    CheckReloadedQueue(second);

    auto* hierarchical = static_cast<AStarHierarchicalNode*>(pools.first);
    for (int i = 0; i < 6; ++i) new (hierarchical + i) AStarHierarchicalNode;
    CheckHierarchicalPool(hierarchical);
}
#endif

} // namespace

int main()
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    CheckTiesAndCapacity();
    Node nodes[128];
    const auto trace = Trace(nodes);
    Check(Trace(nodes) == trace, "same input repeats exactly");
    AStarHierarchicalNode hierarchical[6];
    CheckHierarchicalPool(hierarchical);
#ifdef _WIN64
    CheckHighAddresses(trace);
    CheckHeapRecords();
#endif
    std::uint32_t hash = 2166136261u;
    for (int id : trace) { hash ^= std::uint32_t(id); hash *= 16777619u; }
    Check(trace.size() == 4896 && hash == 0x238b4f0f, "frozen Win32 trace");
    std::printf("priority queue: %zu trace IDs, hash %08x; ties, removals, clear/reuse passed\n", trace.size(), hash);
#ifdef _WIN64
    std::puts("priority queue: high address aliases, root replacement, indexed reload and hierarchical indices passed");
#endif
}
