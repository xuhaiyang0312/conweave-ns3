#ifndef NETWORK_MONITOR_H
#define NETWORK_MONITOR_H

#include <map>
#include <queue>
#include <unordered_map>
#include <vector>

#include "ns3/address.h"
#include "ns3/callback.h"
#include "ns3/custom-header.h"
#include "ns3/event-id.h"
#include "ns3/log.h"
#include "ns3/net-device.h"
#include "ns3/object.h"
#include "ns3/packet.h"
#include "ns3/ptr.h"
#include "ns3/settings.h"
#include "ns3/simulator.h"
#include "network-path.h"

namespace ns3 {

// 定义 Network 类（继承自 Object）
class NetworkMonitor : public Object {
public:
    uint32_t pathNum;        // 路径总数
    std::vector<Ptr<NetworkPath>> pathList; // 路径列表
    std::map<std::string, std::map<uint32_t, Ptr<NetworkPath>>> pathMap; // 路径映射表 <key,<pathId, path>>
    std::map<std::string, std::vector<Ptr<NetworkPath>>> pathListMap; // 路径映射表 <key, pathList>
    std::map<std::string, uint32_t> robinMap; // robin映射表 <key, robinIndex>
    uint32_t totalWQENum;    // 待处理队列元素总数
    
    uint64_t updateTime = 0; //路径更新时刻
    // 构造函数
    NetworkMonitor();
    
    // 打印网络信息
    void print() const;
    
    std::string getPathKey(uint32_t src, uint32_t dst);
    // 将 pathList 转换为 pathMap
    void convertToMap();
};

} // namespace ns3

#endif // NETWORK_MONITOR_H