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
#include "network-path.h"

#include <time.h>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <cmath> // 包含cmath头文件以使用pow函数
#include <cstdint>
#include <algorithm>
#include "ns3/work-queue-element.h"
#include "ns3/credit-entity.h"
NS_LOG_COMPONENT_DEFINE ("Network-Path");

using namespace ns3;
using namespace std;
namespace ns3 {
    NetworkPath::NetworkPath() : src(0), dst(0), velocity(0), hopNum(0) {

    }
  
        // 打印函数
        void NetworkPath::print() const {
          std::cout << "NetworkPath: [SRC: " << src 
                    << ", DST: " << dst 
                    << ", VEL: " << velocity 
                    << ", History: ";
                    
          for (uint32_t val : vHistory) {
              std::cout << val << " ";
          }
          std::cout << "]\n";
      }

    std::string NetworkPath::getIdleKey(uint32_t src, uint32_t dst, uint32_t pathId){
        std::string idleKey = std::to_string(src) + "," + std::to_string(dst)
    + "," + std::to_string(pathId);
        return idleKey;
    }

    bool NetworkPath::isValiable(std::string idleKey){
        if(load.find(idleKey) == load.end()){
            load[idleKey] = 0;
        }
        if(load[idleKey] < 3){
            return true;
        }
        return false;
    }

    uint32_t NetworkPath::getLoad(std::string idleKey){
        if(load.find(idleKey) == load.end()){
            load[idleKey] = 0;
        }
        return load[idleKey];
    }

    void NetworkPath::increaseLoad(std::string idleKey){
        if(load.find(idleKey) == load.end()){
            load[idleKey] = 0;
        }
        load[idleKey]++;
        // assert(load[idleKey] <= 10);
    }

    void NetworkPath::decreaseLoad(std::string idleKey){
        if(load.find(idleKey) == load.end()){
            assert(true);
        }
        load[idleKey]--;
    }

    Ptr<CreditEntity> NetworkPath::getCreditData(std::string idleKey){
        if(creditData.find(idleKey) == creditData.end()){
            creditData[idleKey] = CreateObject<CreditEntity>();
        }
        return creditData[idleKey];
    }

}