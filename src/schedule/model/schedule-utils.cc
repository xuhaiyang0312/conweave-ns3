/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "ns3/object.h"
#include "ns3/ptr.h"
#include <vector>
#include <map>
#include <string>
#include <cstdint>
#include "ns3/network-monitor.h"
#include "ns3/network-path.h"
#include "ns3/work-queue-element.h"
#include "ns3/utility-function.h"
#include "ns3/schedule-utils.h"

namespace ns3 {

    ScheduleUtils::ScheduleUtils() {}
    // 辅助函数：计算arrivalTime所属的区间索引（最高位1的位置）
    uint32_t findHighestBitIndex(uint32_t x) {
    if (x == 0) return 0; // 实际调用时x>=1，安全处理
    uint32_t shift = 0;
    if (x >= (1U << 16)) { shift += 16; x >>= 16; }
    if (x >= (1U << 8))  { shift += 8;  x >>= 8;  }
    if (x >= (1U << 4))  { shift += 4;  x >>= 4;  }
    if (x >= (1U << 2))  { shift += 2;  x >>= 2;  }
    if (x >= (1U << 1))  { shift += 1;           }
    return shift;
  }
    /* ... */
        // 主函数：划分WQE集合
    std::vector<std::vector<Ptr<WQE>>> ScheduleUtils::splitWQE(std::vector<Ptr<WQE>>& input, uint32_t len) {
        // 初始化32个区间（0~31）
        std::vector<std::vector<Ptr<WQE>>> buckets(len);
        
        for (Ptr<WQE> WQE : input) {
            if (WQE->arrivalTime == 0) {
                continue; // 跳过arrivalTime为0的元素
            }
            // 计算所属区间索引
            uint32_t k = 0;
            if(WQE->arrivalTime > Simulator::Now()){
                //到达时间小于当前调度时刻，说明是遗留的WQE，放到第一段
                k = findHighestBitIndex((WQE->arrivalTime - Simulator::Now().GetTimeStep())/1000);
            }
            if(k<len){
                buckets[k].push_back(WQE);
            }else{
                break;
            }
        }
        
        return buckets;
    }
  
  // 计算前N个最大weight的WQE对象
  std::vector<Ptr<WQE>> ScheduleUtils::getTopNValue(std::vector<Ptr<WQE>> wqes) {
    // 处理边界情况
    uint32_t N = wqes.size();
  
    // 定义最小堆比较函数（堆顶为当前最小weight）
    auto cmp = [](Ptr<WQE> a,  Ptr<WQE> b) { 
      return a->weight > b->weight;  // 小顶堆（堆顶最小）
    };
    std::priority_queue<Ptr<WQE>, std::vector<Ptr<WQE>>, decltype(cmp)> minHeap(cmp);
  
    // 遍历所有元素
    for (auto wqe : wqes) {
        if (minHeap.size() < static_cast<size_t>(N)) {
            minHeap.push(wqe);  // 堆未满时直接加入
        } else if (wqe->weight > minHeap.top()->weight) {
            minHeap.pop();      // 移除最小元素
            minHeap.push(wqe);  // 加入更大元素
        }
    }
  
    // 提取堆中结果（升序排列）
    std::vector<Ptr<WQE>> result;
    while (!minHeap.empty()) {
        result.push_back(minHeap.top());
        minHeap.pop();
    }
    // 反转结果得到降序（最大weight在前）
    std::reverse(result.begin(), result.end());
  
    // uint32_t sum = 0;
    // for(const auto wqe : result){
    //   sum += wqe->weight;
    // }
    return result;
  }

    // 自定义哈希函数（针对Ptr的特化）
    struct PtrHash {
        template <typename T>
        size_t operator()(const Ptr<T>& ptr) const {
            // 使用原始指针地址生成哈希值，确保相同对象的多个Ptr具有相同哈希值
            return std::hash<typename std::pointer_traits<T*>::element_type*>()(GetPointer(ptr));
        }
    };
    
    // 自定义相等比较器（针对Ptr的特化）
    struct PtrEqual {
        template <typename T>
        bool operator()(const Ptr<T>& a, const Ptr<T>& b) const {
            // 比较原始指针地址，确保引用计数正确管理
            return GetPointer(a) == GetPointer(b);
        }
    };
    
    /**
     * \brief 高效移除目标向量中与参考向量重复的元素（NS-3专用）
     * 
     * 此函数使用哈希集合实现O(n)时间复杂度，保留元素顺序，
     * 并正确处理NS-3智能指针的引用计数。
     * 
     * \tparam T 对象类型（必须支持NS-3引用计数）
     * \param target 目标向量（输入输出参数）
     * \param reference 参考向量（只读）
     */
    void ScheduleUtils::removeDuplicatesFast(std::vector<Ptr<WQE>>& target, 
                            const  std::vector<Ptr<WQE>>& reference) {
        // 创建引用哈希集合（使用自定义比较器和哈希函数）
        std::unordered_set<Ptr<WQE>, PtrHash, PtrEqual> refSet;
        
        // 将参考向量的所有元素添加到集合
        for (const auto& ptr : reference) {
            // 无需手动管理引用计数，PtrEqual通过GetPointer正确处理
            refSet.insert(ptr);
        }
        
        // 使用remove_if擦除目标中的重复项
        auto newEnd = std::remove_if(target.begin(), target.end(),
            [&refSet](const Ptr<WQE>& ptr) {
                // 在集合中查找当前元素
                return refSet.find(ptr) != refSet.end();
            }
        );
        
        // 实际擦除重复元素
        target.erase(newEnd, target.end());
    }
}

