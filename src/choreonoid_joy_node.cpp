#include <cnoid/Joystick>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/joy.hpp>
#include <chrono>
#include <memory>
#include <string>
#include <utility>

using namespace std::chrono_literals;
using sensor_msgs::msg::Joy;

class Choreonoid2JoyNode : public rclcpp::Node
{
public:
    Choreonoid2JoyNode();

private:
    enum class DeviceState { Unknown, Disconnected, Ready };

    cnoid::Joystick joystick;
    rclcpp::Publisher<Joy>::SharedPtr publisher;
    rclcpp::TimerBase::SharedPtr timer;
    DeviceState deviceState;
    bool stateChanged;

    void update();
};


Choreonoid2JoyNode::Choreonoid2JoyNode()
    : Node("choreonoid_joy2"),
      joystick(declare_parameter<std::string>("device_name", "/dev/input/js0").c_str()),
      deviceState(DeviceState::Unknown),
      stateChanged(false)
{
    auto topicName = declare_parameter<std::string>("topic_name", "joy");
    publisher = create_publisher<Joy>(topicName, 10);

    joystick.sigButton().connect([this](int, bool){ stateChanged = true; });
    joystick.sigAxis().connect([this](int, double){ stateChanged = true; });
    timer = create_wall_timer(16.6ms, [this](){ update(); });

    RCLCPP_INFO(get_logger(), "Node initialized with device: %s, topic: %s",
                joystick.device().c_str(), topicName.c_str());
}


void Choreonoid2JoyNode::update()
{
    if((!joystick.isReady() && !joystick.makeReady()) || !joystick.readCurrentState()){
        if(deviceState != DeviceState::Disconnected){
            RCLCPP_WARN(get_logger(), "Joystick \"%s\" is not ready. Retrying...", joystick.device().c_str());
            deviceState = DeviceState::Disconnected;
        }
        stateChanged = false;
        return;
    }
    if(deviceState != DeviceState::Ready){
        RCLCPP_INFO(get_logger(), "Joystick \"%s\" is ready.", joystick.device().c_str());
        deviceState = DeviceState::Ready;
    }
    if(!stateChanged){
        return;
    }

    auto msg = std::make_unique<Joy>();
    msg->header.stamp = now();
    msg->header.frame_id = "joy";

    int numAxes = joystick.numAxes();
    msg->axes.resize(numAxes);
    for(int i = 0; i < numAxes; ++i){
        msg->axes[i] = static_cast<float>(joystick.getPosition(i));
    }

    int numButtons = joystick.numButtons();
    msg->buttons.resize(numButtons);
    for(int i = 0; i < numButtons; ++i){
        msg->buttons[i] = joystick.getButtonState(i) ? 1 : 0;
    }

    publisher->publish(std::move(msg));
    stateChanged = false;
}


int main(int argc, char** argv)
{
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<Choreonoid2JoyNode>());
    rclcpp::shutdown();
    return 0;
}
