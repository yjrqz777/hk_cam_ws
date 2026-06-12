//
// Created by yjrqz on 2024/5/10.
//
#include "hk_cam/hk_class.h"
bool need_exit = true;
LONG nport = 1;



HK_Node::HK_Node(std::string name) : Node(name)
{
    RCLCPP_INFO(this->get_logger(), "hk_node init ...");
    pub_img = this->create_publisher<sensor_msgs::msg::Image>("hk_img",
                                                              10);
    ptz_control_service = this->create_service<hk_interfaces::srv::HkCamSrv>("PtzControl",
                                                           std::bind(&HK_Node::ptz_control_callback,
                                                                     this,
                                                                     std::placeholders::_1,
                                                                     std::placeholders::_2),
                                                                     rmw_qos_profile_services_default
                                                                     );
    RCLCPP_INFO(this->get_logger(), "ptz_control_service init ...");
//    timer_ = this->create_wall_timer(std::chrono::milliseconds(1),std::bind(&HK_Node::timer_callback, this));
    publish_thread_ = std::thread(&HK_Node::publish_loop, this);
    thread_flag_ = 0;
}
//    HK_Node::hk_show2();


void HK_Node::publish_loop() {
    // 持续发布消息，不使用定时器
    while (rclcpp::ok()) {
        if(thread_flag_==1)
        {
            HK_Node::hk_show2();
            // 简单的休眠以减少发布频率（可选）
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if(thread_flag_==0)std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}



void HK_Node::timer_callback() {
    /*设置日志级别*/
    HK_Node::hk_show2();
//    this->get_logger().set_level((rclcpp::Logger::Level)RCUTILS_LOG_SEVERITY_DEBUG);
    std::cout<<"======================================================"<<std::endl;
//    RCLCPP_DEBUG(this->get_logger(), "我是DEBUG级别的日志，我被打印出来了!");
//    RCLCPP_INFO(this->get_logger(), "我是INFO级别的日志，我被打印出来了!");
//    RCLCPP_WARN(this->get_logger(), "我是WARN级别的日志，我被打印出来了!");
//    RCLCPP_ERROR(this->get_logger(), "我是ERROR级别的日志，我被打印出来了!");
//    RCLCPP_FATAL(this->get_logger(), "我是FATAL级别的日志，我被打印出来了!");
}

void PsDataCallBack(LONG lRealHandle, DWORD dwDataType, BYTE *pPacketBuffer, DWORD nPacketSize, void *pUser)
{
//    printf("--回调");
    if (dwDataType == NET_DVR_SYSHEAD)
    {
        PlayM4_SetStreamOpenMode(nport, 0);
        if (PlayM4_OpenStream(nport, pPacketBuffer, nPacketSize, 1024 * 1024))
            if (PlayM4_Play(nport, NULL))
                std::cout << "播放库播放成功" << std::endl;
            else
                std::cout << "播放库播放失败" << std::endl;
        else
            std::cout << "播放库打开流失败" << std::endl;
    }
    else if (dwDataType == NET_DVR_STREAMDATA)
        PlayM4_InputData(nport, pPacketBuffer, nPacketSize);
}

int HK_Node::GetStream()
{
//    int PlayHandleV40 = 0;
    //    char *sIP = ini.readstring(sSection, "ip", "error", dwSize);
    //    int iPort = ini.readinteger(sSection, "port", 0);
    //    char *sUserName = ini.readstring(sSection, "username", "error", dwSize);
    //    char *sPassword = ini.readstring(sSection, "password", "error", dwSize);
    //    int iChannel = ini.readinteger(sSection, "channel", 1);
    //    char *sIP = "192.168.44.64";
    //    char *sUserName = "admin";
    //    char *sPassword = "air12345678";
    NET_DVR_DEVICEINFO_V30 struDeviceInfo;
    // Camera connection is currently deployment-specific and kept here for the robot image.
    int iUserID = NET_DVR_Login_V30("192.168.44.64", 8011, "admin", "air12345678", &struDeviceInfo);
    if (iUserID >= 0)
    {
        this->lUserID = iUserID;
        NET_DVR_PREVIEWINFO struPreviewInfo = {0};
        struPreviewInfo.lChannel = 1;
        struPreviewInfo.dwStreamType = 1;
        struPreviewInfo.dwLinkMode = 1;
        struPreviewInfo.bBlocked = 1;
        struPreviewInfo.hPlayWnd = NULL;
        struPreviewInfo.bPassbackRecord = 0;
        this->PlayHandleV40 = NET_DVR_RealPlay_V40(iUserID, &struPreviewInfo, PsDataCallBack, NULL);
        if (this->PlayHandleV40 >= 0)
            printf("[GetStream]---RealPlay %d success, \n", 1, NET_DVR_GetLastError());
        else
            printf("[GetStream]---RealPlay %d failed, error = %d\n", 1, NET_DVR_GetLastError());
    }
    else
    {
        printf("[GetStream]---Login failed, error = %d\n", NET_DVR_GetLastError());
        need_exit = false;
        NET_DVR_Cleanup();
        rclcpp::shutdown();
//        exit;
    }

    return iUserID; // return iRealPlayHandle;
}
/*
    NET_DVR_PTZControl(this->PlayHandleV40,TILT_DOWN,0);
    ZOOM_IN	11	焦距变大(倍率变大)
    ZOOM_OUT	12	焦距变小(倍率变小)
    FOCUS_NEAR	13	焦点前调
    FOCUS_FAR	14	焦点后调
    TILT_UP	21	云台上仰
    TILT_DOWN	22	云台下俯
    PAN_LEFT	23	云台左转
    PAN_RIGHT	24	云台右转
    云台停止动作或开始动作：0－开始，1－停止
    TRUE表示成功，FALSE表示失败

# request
uint8 mode
uint8 on_off
uint16 point_id
uint8 thread_flag
uint8 pic_num
uint8 get_pic
string get_pic_name
string picname
---
# response
bool success
uint8 errcode
string errtext


 */
void HK_Node::ptz_control_callback(const hk_interfaces::srv::HkCamSrv::Request::SharedPtr request,
                          const hk_interfaces::srv::HkCamSrv::Response::SharedPtr response)
{
    RCLCPP_INFO(this->get_logger(), "mode = %d,\non_off = %d,\npoint_id= %d,\nthread_flag=%d,\npic_num=%d,\nget_pic=%d,\nget_pic_name=%s,\npicname=%s\n",request->mode,request->on_off,request->point_id,request->thread_flag,request->pic_num,request->get_pic,request->get_pic_name.c_str(),request->picname.c_str());
    bool res = false;
//    ptz_cmdx = request->mode;
    if(request->get_pic)
    {
    RCLCPP_WARN(this->get_logger(), "-------1-------\n");
    NET_DVR_JPEGPARA pic_arg;
    pic_arg.wPicSize = 9;
    pic_arg.wPicQuality = 0;
    RCLCPP_WARN(this->get_logger(), "-------2-------\n");
    RCLCPP_WARN(this->get_logger(), "get_pic_name = %s\n",request->get_pic_name.c_str());
    std::string pic_name = request->get_pic_name;
    // char sPicFileName[pic_name.size() + 1];
    // std::strcpy(sPicFileName, pic_name.c_str());

    // std::string pic_name = request->get_pic_name;
    // std::vector<char> sPicFileName(pic_name.begin(), pic_name.end());
    // sPicFileName.push_back('\0');  // 确保空终止符存在
    // if(NET_DVR_CaptureJPEGPicture(this->lUserID, 1, this->pic_arg, sPicFileName.data()))
    
    char* charPtr = new char[pic_name.length() + 1]; // +1 for the null terminator  
    std::strcpy(charPtr, pic_name.c_str()); // 使用C字符串函数strcpy来复制内容  

    if(NET_DVR_CaptureJPEGPicture(this->lUserID,1,&pic_arg,charPtr))
    // if(NET_DVR_CaptureJPEGPicture(this->lUserID, 1, this->pic_arg, pic_name.c_str()))
    {
        response->success = true;
        response->errcode = 0;
    }
    else
    {
        response->success = false;
        response->errcode = NET_DVR_GetLastError(); 
    }
    // std::memset(sPicFileName, 0, sizeof(sPicFileName));
    delete[] charPtr;

    }
    else if( (request->mode>=11 && request->mode<=14) ||  (request->mode>=21 && request->mode<=24) )
    {
        res = NET_DVR_PTZControl(this->PlayHandleV40,request->mode,0);
        if (res)
        {
            usleep(100);
            res = NET_DVR_PTZControl(this->PlayHandleV40,request->mode,1);
            response->success = true;
            response->errcode = 0;
            response->errtext = "NULL";
        }
        else
        {
            response->errcode = NET_DVR_GetLastError(); 
        }
    }
    else if(request->mode==39)
    {
        // RCLCPP_INFO(this->get_logger(), "request->point_id = %d\n",request->point_id);
        int lRet = NET_DVR_PTZPreset_Other(this->lUserID,1,39,request->point_id);
        if(lRet == 0)
        {
            // RCLCPP_INFO(this->get_logger(), "失败\n");
            // printf("失败");
            NET_DVR_PTZPreset_Other(this->lUserID, 1, 39 , 300);
            response->errcode = NET_DVR_GetLastError(); 
            response->success = false;
        }
        else
        {

            response->success = true;
            response->errtext = "NULL";
        }

    }
    else
    {
        response->success = false;
        response->errcode = 99;
        response->errtext = "err mode";
    }
    
        // lRet = self.Objdll.NET_DVR_PTZPreset_Other(self.lUserId, 1, 39 , id)
        // if lRet == 0:
        //     self.Objdll.NET_DVR_PTZPreset_Other(self.lUserId, 1, 39 , 300)
        // else:
        //     print('开始转到指定位置')
    // /SDCARD/picture/1.jpg
   this->thread_flag_ = request->thread_flag;

}

int HK_Node::hk_show2()
{
//    sleep(1);
    static DWORD dwPicSize = 1024 * 1024 * 3;
    static PBYTE pJpeg2 = NULL;
    static DWORD size = 0;
    BOOL ret = 0;
//    std::cout << "nport = " << nport << std::endl;
    if (need_exit)
    {
        /* code */
        pJpeg2 = new unsigned char[dwPicSize];

        ret = PlayM4_GetJPEG(nport, pJpeg2, dwPicSize, &size);

        cv::Mat frame(1, size, CV_8UC1, pJpeg2);
//        std::cout << ret << std::endl;
        cv::Mat image = cv::imdecode(frame, cv::IMREAD_COLOR);
        //        cv::Mat grayImg;
        // 将彩色图像转换为灰度图像
        //        cv::cvtColor(image, grayImg, cv::COLOR_BGR2GRAY);
//        cv::Size size = image.size();
//        std::cout << "Width: " << size.width << ", Height: " << size.height << std::endl;

        // 定义剪裁区域，这里我们剪裁图片的中心部分
        //        int crop_x = size.width / 4;
        //        int crop_y = size.height / 4;
        //        int crop_width = size.width / 2;
        //        int crop_height = size.height / 2;
//        cv::Rect roi1(0, 0, size.width/2, size.height/2);
//        cv::Rect roi2(size.width/2, 0, size.width/2, size.height/2);
//        cv::Rect roi3(0, size.height/2, size.width/2, size.height/2);
//        cv::Rect roi4(size.width/2, size.height/2, size.width/2, size.height/2);
        // 剪裁图片
        cv::Mat cropped_img1 = image;
//        cv::Mat cropped_img2 = image(roi2);
//        cv::Mat cropped_img3 = image(roi3);
//        cv::Mat cropped_img4 = image(roi4);
        // cv::Mat color_image(1080, 1920, CV_8UC3);
        cv::Mat frame2;
        frame2 = cropped_img1;

        auto msg = sensor_msgs::msg::Image();
        msg.header.stamp = this->now();
        msg.header.frame_id = "2";

        msg.width = frame2.cols;
        msg.height = frame2.rows;
        msg.encoding = "bgr8";
        msg.is_bigendian = false;
        msg.step = frame2.cols * frame2.rows;
        sensor_msgs::msg::Image::_data_type data_msg;
        data_msg.resize(frame2.total() * frame2.elemSize());
        std::memcpy(
            data_msg.data(), frame2.data,
            frame2.total() * frame2.elemSize());
        msg.data = data_msg;
//        std::cout << msg.width << std::endl;
        pub_img->publish(msg);
        // 检查图像是否正确解码
        if (!image.empty())
        {
        //    cv::imshow("Decoded JPEG Image1", cropped_img1);
//            cv::imshow("Decoded JPEG Image2", cropped_img2);
//            cv::imshow("Decoded JPEG Image3", cropped_img3);
//            cv::imshow("Decoded JPEG Image4", cropped_img4);
            // 等待按键事件，0表示无限等待
        //    cv::waitKey(1);

        }
        else
        {
            std::cerr << "无法解码JPEG图像数据" << std::endl;
        }

        delete[] pJpeg2;
    }
}





//int HK_Node::hk_show()
//{
//    auto msg = sensor_msgs::msg::Image();
//
//    msg.header.stamp = this->now();
//    msg.header.frame_id = "1";
//    cv::VideoCapture cap;
//    cv::Mat frame;
//    int deviceID = 0;
//    int apiID = cv::CAP_ANY;
//    cap.open(deviceID + apiID);
//    if (!cap.isOpened())
//    {
//        std::cerr << "ERROR! Unable to open camera" << std::endl;
//        return -1;
//    }
//    while (need_exit)
//    {
//        // 循环读取图片;
//        if (!cap.read(frame))
//        {
//            std::cout << "No frame" << std::endl;
//            cv::waitKey(0);
//        }
//        msg.width = frame.cols;
//        msg.height = frame.rows;
//        msg.encoding = "bgr8";
//        msg.is_bigendian = false;
//        msg.step = frame.cols * 3;
//        sensor_msgs::msg::Image::_data_type data_msg;
//        data_msg.resize(frame.total() * frame.elemSize());
//        std::memcpy(
//            data_msg.data(), frame.data,
//            frame.total() * frame.elemSize());
//        msg.data = data_msg;
//
//        pub_img->publish(msg);
//        //        std::this_thread::sleep_for(std::chrono::seconds(1));
//        // 显示图片;
//        cv::imshow("Output Window", frame);
//
//        if (cv::waitKey(1) >= 0)
//        {
//            cv::destroyAllWindows();
//            break;
//        };
//    }
//}
