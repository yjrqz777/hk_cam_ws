#include <iostream>
#include <signal.h>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp/logger.hpp>

#include "hk_cam/hk_class.h"


void ExitHandler(int sig)
{
    (void)sig;
    need_exit = false;
    std::cout << "--------------------------shutdown" << std::endl;
    cv::destroyAllWindows();
    NET_DVR_Cleanup();
    rclcpp::shutdown();
}

int main(int argc, char *argv[])
{
    NET_DVR_Init();
    std::cout << "PlayM4_GetPort(&nport); = " << PlayM4_GetPort(&nport) << std::endl;
    rclcpp::init(argc, argv);

    auto node = std::make_shared<HK_Node>("hk_node");
    int iUserID = node->GetStream();
    std::cout << "iUserID=" << iUserID << "\r"
              << NET_DVR_GetLastError() << std::endl;
    if (iUserID >= 0)
    {
        signal(SIGINT, ExitHandler);
        rclcpp::executors::MultiThreadedExecutor executor;
        executor.add_node(node);
        executor.spin();
    }
    return 0;
}
