#include <cnoid/SharedJoystick>
#include <cnoid/SimpleController>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/joy.hpp>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

using namespace cnoid;
using sensor_msgs::msg::Joy;

class JoyTopicSubscriberController : public SimpleController, public JoystickInterface
{
public:
    virtual bool initialize(SimpleControllerIO* io) override;
    virtual bool start() override;
    virtual void stop() override;

    virtual int numAxes() const override;
    virtual int numButtons() const override;
    virtual bool readCurrentState() override;
    virtual double getPosition(int axis) const override;
    virtual bool getButtonState(int button) const override;

private:
    std::string controllerName;
    std::string topicName;
    rclcpp::Node::SharedPtr node;
    rclcpp::Subscription<Joy>::SharedPtr subscription;
    rclcpp::executors::SingleThreadedExecutor::UniquePtr executor;
    std::thread executorThread;
    std::mutex stateMutex;
    Joy::ConstSharedPtr latestState;
    Joy::ConstSharedPtr currentState;
};


bool JoyTopicSubscriberController::initialize(SimpleControllerIO* io)
{
    controllerName = io->controllerName();
    topicName = "joy";
    auto options = io->options();
    for(size_t i = 0; i + 1 < options.size(); ++i){
        if(options[i] == "topic" && !options[i + 1].empty()){
            topicName = options[i + 1];
            break;
        }
    }

    currentState = latestState = std::make_shared<Joy>();
    auto joystick = io->getOrCreateSharedObject<SharedJoystick>("joystick");
    joystick->setJoystick(this);
    return true;
}


bool JoyTopicSubscriberController::start()
{
    node = std::make_shared<rclcpp::Node>(controllerName);
    subscription = node->create_subscription<Joy>(
        topicName, 1, [this](Joy::ConstSharedPtr msg){
            std::lock_guard<std::mutex> lock(stateMutex);
            latestState = std::move(msg);
        });

    executor = std::make_unique<rclcpp::executors::SingleThreadedExecutor>();
    executor->add_node(node);
    executorThread = std::thread([this](){ executor->spin(); });
    return true;
}


void JoyTopicSubscriberController::stop()
{
    if(executor){
        executor->cancel();
        executorThread.join();
        executor->remove_node(node);
        executor.reset();
        subscription.reset();
        node.reset();
    }
}


int JoyTopicSubscriberController::numAxes() const
{
    return static_cast<int>(currentState->axes.size());
}


int JoyTopicSubscriberController::numButtons() const
{
    return static_cast<int>(currentState->buttons.size());
}


bool JoyTopicSubscriberController::readCurrentState()
{
    std::lock_guard<std::mutex> lock(stateMutex);
    currentState = latestState;
    return true;
}


double JoyTopicSubscriberController::getPosition(int axis) const
{
    if(axis >= 0 && axis < numAxes()){
        return currentState->axes[axis];
    }
    return 0.0;
}


bool JoyTopicSubscriberController::getButtonState(int button) const
{
    return button >= 0 && button < numButtons() && currentState->buttons[button];
}


CNOID_IMPLEMENT_SIMPLE_CONTROLLER_FACTORY(JoyTopicSubscriberController)
