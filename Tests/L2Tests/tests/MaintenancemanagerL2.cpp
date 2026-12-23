#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "L2Tests.h"
#include "L2TestsMock.h"
#include <fstream>
#include <iostream>
#include <condition_variable>

using ::testing::_;
using ::testing::Invoke;
using ::testing::Test;
using ::testing::StrEq;
using namespace WPEFramework;

/*
#define TEST_LOG(x, ...) fprintf( stderr, "\033[1;32m[%s:%d](%s)<PID:%d><TID:%d>" x "\n\033[0m", __FILE__, __LINE__, __FUNCTION__, getpid(), gettid(), ##__VA_ARGS__); fflush(stderr);

#define JSON_TIMEOUT   (1000)
*/
#define MAINTENANCEMANAGER_CALLSIGN  _T("org.rdk.MaintenanceManager")
#define MAINTENANCEMANAGERL2TEST_CALLSIGN _T("L2tests.1")

/* WhoAmI delays MAINTENANCE_STARTED until AuthService and knowWhoAmI() finish.
 * Poll for that status. 60s covers the AuthService and SecManager retries. */
#define WHOAMI_GATE_TIMEOUT_SEC 60



class MaintenanceManagerTest : public L2TestMocks {
protected:
    virtual ~MaintenanceManagerTest() override;
    /* Fills results from the poll that first sees MAINTENANCE_STARTED.
     * Returns false when the gate does not publish that status in time. */
    bool waitForMaintenanceStarted(JsonObject &results, uint32_t &status, std::string &lastStatus);

public:
    MaintenanceManagerTest();
};


MaintenanceManagerTest::MaintenanceManagerTest() : L2TestMocks() {
    
    std::ofstream devicePropertiesFile("/etc/device.properties");
    if (devicePropertiesFile.is_open()) {
        devicePropertiesFile << "WHOAMI_SUPPORT=true";
        devicePropertiesFile.close();
        
    std::ifstream devicePropertiesFile("/etc/device.properties");
    if (!devicePropertiesFile) {
        std::cerr << "Failed to open /etc/device.properties for reading." << std::endl;
    }

    std::string line;
    while (std::getline(devicePropertiesFile, line)) {
        std::cout << line << std::endl;
    }
    }

    IARM_EventHandler_t               controlEventHandler_;
    uint32_t status = Core::ERROR_GENERAL;
    status = ActivateService("org.rdk.MaintenanceManager");
    EXPECT_EQ(Core::ERROR_NONE, status);
    status =ActivateService("org.rdk.Network");
    EXPECT_EQ(Core::ERROR_NONE, status);
    status =ActivateService("org.rdk.SecManager");
    EXPECT_EQ(Core::ERROR_NONE, status);
    status =ActivateService("org.rdk.AuthService");
    EXPECT_EQ(Core::ERROR_NONE, status);
}

MaintenanceManagerTest::~MaintenanceManagerTest() {
    uint32_t status = Core::ERROR_GENERAL;
    sleep(6);
    status = DeactivateService("org.rdk.MaintenanceManager");
}

bool MaintenanceManagerTest::waitForMaintenanceStarted(JsonObject &results, uint32_t &status, std::string &lastStatus)
{
    JsonObject params;
    lastStatus = "unavailable";
    status = Core::ERROR_GENERAL;
    for (int elapsed = 0; elapsed < WHOAMI_GATE_TIMEOUT_SEC; ++elapsed)
    {
        status = InvokeServiceMethod("org.rdk.MaintenanceManager", "getMaintenanceActivityStatus", params, results);
        if (status == Core::ERROR_NONE)
        {
            lastStatus = results["maintenanceStatus"].String();
            if (lastStatus == "MAINTENANCE_STARTED")
            {
                return true;
            }
        }
        sleep(1);
    }
    return false;
}

TEST_F(MaintenanceManagerTest,Unsolicited_Maintenance)
{
    uint32_t status = Core::ERROR_GENERAL;
    JsonObject params,params1;
    JsonObject results,results1;
    params["maintenanceMode"] = "BACKGROUND";
    params["optOut"] = "IGNORE_UPDATE";
    std::string lastStatus;
    ASSERT_TRUE(waitForMaintenanceStarted(results1, status, lastStatus))
        << "WhoAmI gate did not publish MAINTENANCE_STARTED within " << WHOAMI_GATE_TIMEOUT_SEC
        << "s, last status=" << lastStatus;
    ASSERT_EQ(results1["maintenanceStatus"].String(), "MAINTENANCE_STARTED");
    ASSERT_EQ(results1["isRebootPending"].Boolean(), false);
    ASSERT_EQ(results1["success"].Boolean(), true);

    // getMaintenanceStartTime - does not return Start Time
    ASSERT_EQ(status, Core::ERROR_NONE);
    status = InvokeServiceMethod("org.rdk.MaintenanceManager", "getMaintenanceStartTime", params, results);
    ASSERT_EQ(status, Core::ERROR_NONE);
    
    status = InvokeServiceMethod("org.rdk.MaintenanceManager", "setMaintenanceMode", params, results);
    ASSERT_EQ(status, Core::ERROR_NONE);

    //stopMaintenance on an active Maintenance Cycle
    status = InvokeServiceMethod("org.rdk.MaintenanceManager","stopMaintenance",params1, results1);
    ASSERT_EQ(results1["success"].Boolean(), true);
    ASSERT_EQ(status, Core::ERROR_NONE);
    
    sleep(5);
    status = InvokeServiceMethod("org.rdk.MaintenanceManager","getMaintenanceActivityStatus",params1, results1);
    ASSERT_EQ(results1["maintenanceStatus"].String(), "MAINTENANCE_ERROR");
    ASSERT_EQ(results1["isRebootPending"].Boolean(), false);
    ASSERT_EQ(status, Core::ERROR_NONE);
    ASSERT_EQ(results1["success"].Boolean(), true);

    // stopMaintenance on an inactive Maintenance. The RPC status stays ERROR_NONE;
    // the rejection is success=false.
    status = InvokeServiceMethod("org.rdk.MaintenanceManager","stopMaintenance",params1, results1);
    ASSERT_EQ(results1["success"].Boolean(), false);
    ASSERT_EQ(status, Core::ERROR_NONE);
}
// getMaintenanceStartTime jsonRPC returns Start Time
TEST_F(MaintenanceManagerTest, getMaintenanceStartTime_json_rpc)
{
    uint32_t status = Core::ERROR_GENERAL;
    JsonObject params1, results1;
    
    std::ofstream MaintenanceManagerConfFile("/opt/rdk_maintenance.conf");
    
    if (MaintenanceManagerConfFile.is_open()) {
        MaintenanceManagerConfFile << "start_hr=\"8\"\n";
        MaintenanceManagerConfFile << "start_min=\"30\"\n";
        MaintenanceManagerConfFile << "tz_mode=\"UTC\"\n"; 
        MaintenanceManagerConfFile.close();
        
        std::ifstream MaintenanceManagerConfFile("/opt/rdk_maintenance.conf");
        if (!MaintenanceManagerConfFile) {
            std::cerr << "Failed to open /opt/rdk_maintenance.conf for reading." << std::endl;
        }

        std::string line;
        while (std::getline(MaintenanceManagerConfFile, line)) {
            std::cout << line << std::endl;
        }
    status = InvokeServiceMethod("org.rdk.MaintenanceManager", "getMaintenanceStartTime", params1, results1);
    ASSERT_EQ(results1["success"].Boolean(), true);
    ASSERT_EQ(status, Core::ERROR_NONE);
    }

}
//getMaintenanceActivityStatus jsonRPC
TEST_F(MaintenanceManagerTest,getMaintenanceActivityStatus)
{
    uint32_t status = Core::ERROR_GENERAL;
    JsonObject params1;
    JsonObject results1;
    std::string lastStatus;
    ASSERT_TRUE(waitForMaintenanceStarted(results1, status, lastStatus))
        << "WhoAmI gate did not publish MAINTENANCE_STARTED within " << WHOAMI_GATE_TIMEOUT_SEC
        << "s, last status=" << lastStatus;
    ASSERT_EQ(results1["maintenanceStatus"].String(), "MAINTENANCE_STARTED");
    ASSERT_EQ(status, Core::ERROR_NONE);
}

//setMaintenanceMode json RPC
TEST_F(MaintenanceManagerTest,setMaintenanceMode_json_rpc)
{
    uint32_t status = Core::ERROR_GENERAL;
     JsonObject params;
    JsonObject results;
    params["maintenanceMode"] = "BACKGROUND";
    params["optOut"] = "IGNORE_UPDATE";
    status = InvokeServiceMethod("org.rdk.MaintenanceManager", "setMaintenanceMode", params, results);
    ASSERT_EQ(status, Core::ERROR_NONE);
}

//stopMaintenance on an active Maintenance Cycle
// TEST_F(MaintenanceManagerTest,stopMaintenance)
// {
//     uint32_t status = Core::ERROR_GENERAL;
//     JsonObject params1, results1;
//     status = InvokeServiceMethod("org.rdk.MaintenanceManager","stopMaintenance",params1, results1);
//     ASSERT_EQ(results1["success"].Boolean(), true);
//     ASSERT_EQ(status, Core::ERROR_NONE);
// }

//startMaintenance jsonPRC Test on an active Maintenance Cycle
TEST_F(MaintenanceManagerTest, startMaintenance_active_maintenance)
{
    JsonObject  params1, results1;
    uint32_t status = Core::ERROR_GENERAL;
    std::string lastStatus;
    ASSERT_TRUE(waitForMaintenanceStarted(results1, status, lastStatus))
        << "WhoAmI gate did not publish MAINTENANCE_STARTED within " << WHOAMI_GATE_TIMEOUT_SEC
        << "s, last status=" << lastStatus;

    status = InvokeServiceMethod("org.rdk.MaintenanceManager", "startMaintenance", params1, results1);
    /* Rejected because a cycle is already STARTED. RPC status stays ERROR_NONE. */
    ASSERT_EQ(status, Core::ERROR_NONE);
    ASSERT_EQ(results1["success"].Boolean(), false);

    status = InvokeServiceMethod("org.rdk.MaintenanceManager","getMaintenanceActivityStatus",params1, results1);
    ASSERT_EQ(results1["maintenanceStatus"].String(), "MAINTENANCE_STARTED");
    ASSERT_EQ(results1["isRebootPending"].Boolean(), false);
    ASSERT_EQ(status, Core::ERROR_NONE);
    ASSERT_EQ(results1["success"].Boolean(), true);
}
TEST_F(MaintenanceManagerTest, Solicited_maintenance)
{
    uint32_t status = Core::ERROR_GENERAL;
    JsonObject params1, results1;
    std::string lastStatus;
    ASSERT_TRUE(waitForMaintenanceStarted(results1, status, lastStatus))
        << "WhoAmI gate did not publish MAINTENANCE_STARTED within " << WHOAMI_GATE_TIMEOUT_SEC
        << "s, last status=" << lastStatus;
    status = InvokeServiceMethod("org.rdk.MaintenanceManager","stopMaintenance",params1, results1);
    ASSERT_EQ(results1["success"].Boolean(), true);
    ASSERT_EQ(status, Core::ERROR_NONE);
    sleep(5);
    status = InvokeServiceMethod("org.rdk.MaintenanceManager", "startMaintenance", params1, results1);
    ASSERT_EQ(status, Core::ERROR_NONE);  

    status = InvokeServiceMethod("org.rdk.MaintenanceManager","stopMaintenance",params1, results1);
    ASSERT_EQ(results1["success"].Boolean(), true);
    ASSERT_EQ(status, Core::ERROR_NONE);
    
    status = InvokeServiceMethod("org.rdk.MaintenanceManager","getMaintenanceActivityStatus",params1, results1);
    ASSERT_EQ(results1["maintenanceStatus"].String(), "MAINTENANCE_ERROR");
    ASSERT_EQ(results1["isRebootPending"].Boolean(), true);
    ASSERT_EQ(status, Core::ERROR_NONE);
    ASSERT_EQ(results1["success"].Boolean(), true);
}

TEST_F(MaintenanceManagerTest, getMaintenanceMode_json_rpc)
{
    uint32_t status = Core::ERROR_GENERAL;
    JsonObject params1, results1;
    status = InvokeServiceMethod("org.rdk.MaintenanceManager", "getMaintenanceMode", params1, results1);
    ASSERT_EQ(status, Core::ERROR_NONE);
}


