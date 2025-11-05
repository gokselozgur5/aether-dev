#include <rclcpp/rclcpp.hpp>
#include "aether_interfaces/msg/action.hpp"

class ActionDispatcherNode : public rclcpp::Node
{
public:
  ActionDispatcherNode() : Node("action_dispatcher")
  {
    RCLCPP_INFO(this->get_logger(), "Action dispatcher node started");
    // TODO: Subscribe to Action messages from aether_core
    // TODO: Implement action routing and shell tool execution
  }

private:
  // TODO: Add subscriber and action handling logic
};

int main(int argc, char** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<ActionDispatcherNode>());
  rclcpp::shutdown();
  return 0;
}
