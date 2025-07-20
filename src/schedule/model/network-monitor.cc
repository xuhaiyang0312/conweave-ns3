#include <ns3/assert.h>
#include <ns3/rdma-client-helper.h>
#include <ns3/rdma-client.h>
#include <ns3/rdma-driver.h>
#include <ns3/rdma.h>
#include <ns3/sim-setting.h>
#include <ns3/switch-node.h>

#include "ns3/applications-module.h"
#include "ns3/broadcom-node.h"
#include "ns3/conga-routing.h"
#include "ns3/conweave-voq.h"
#include "ns3/core-module.h"
#include "ns3/error-model.h"
#include "ns3/global-route-manager.h"
#include "ns3/internet-module.h"
#include "ns3/ipv4-static-routing-helper.h"
#include "ns3/letflow-routing.h"
#include "ns3/packet.h"
#include "ns3/point-to-point-helper.h"
#include "ns3/qbb-helper.h"
#include "ns3/qbb-net-device.h"
#include "ns3/rdma-hw.h"
#include "ns3/settings.h"
#include "network-monitor.h"
#include "network-path.h"

#include <time.h>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <cmath> // 包含cmath头文件以使用pow函数
#include <cstdint>
#include <algorithm>
NS_LOG_COMPONENT_DEFINE ("Network-Monitor");

using namespace ns3;
using namespace std;
namespace ns3 {

  NetworkMonitor::NetworkMonitor() : pathNum(0), pathList(), totalWQENum(0){}
  
        // 打印函数
        void NetworkMonitor::print() const {
          std::cout << "Network: [PathNum: " << pathNum 
                    << ", Paths:\n";
                    
          for (const auto& path : pathList) {
              std::cout << "  ";
              path->print();
          }
          std::cout << "]\n";
      }
    
    string NetworkMonitor::getPathKey(uint32_t src, uint32_t dst){
        // uint32_t srcIp = Settings::node_id_to_ip(src).Get();
        // uint32_t srcTorId =  Settings::hostIp2SwitchId[srcIp];  // hostIP -> connected switch's ID
        // uint32_t dstIp = Settings::node_id_to_ip(dst).Get();
        // uint32_t dstTorId =  Settings::hostIp2SwitchId[dstIp];  // hostIP -> connected switch's ID
        // if(srcTorId == dstTorId){
            // return "";
        // }else{
            // return std::to_string(srcTorId) + "," + 
            // std::to_string(dstTorId);
        // }
        return std::to_string(src) + "," + 
            std::to_string(dst);
    }
    // 转换函数：将 pathList 转换为 map<String, vector<Ptr<NetworkPath>>>
    void NetworkMonitor::convertToMap() {
        pathMap.clear();  // 清空旧数据避免重复
        robinMap.clear();
        pathListMap.clear();
        for (const auto& pathPtr : pathList) {
            std::string key = getPathKey(pathPtr->src,pathPtr->dst);
            pathMap[key][pathPtr->id] = pathPtr;  // 正常使用 operator[]
            robinMap[key] = 0;
            pathListMap[key].push_back(pathPtr);
        }
    }
    
}