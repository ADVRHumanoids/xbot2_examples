#ifndef XBOT2_EXAMPLES_GCOMP_EXAMPLE_H
#define XBOT2_EXAMPLES_GCOMP_EXAMPLE_H

#include <utility>
#include <vector>

#include <xbot2/rt_plugin/control_plugin.h>

namespace XBot {

/**
 * @brief Publishes model-based gravity compensation through HAL SafeEffort.
 *
 * The `~enabled_chains` parameter lists the SRDF chains the plugin commands.
 * The plugin uses their revolute and prismatic joints that have matching HAL
 * devices and publishes only to joints for which it holds SafeEffort.
 */
class GCompExample : public ControlPlugin
{
public:
    using ControlPlugin::ControlPlugin;

    /**
     * @brief Resolves the configured joints and allocates the effort buffer.
     * @return True on success, or false if the chain parameter is missing or
     *         names a chain absent from the model.
     */
    bool on_initialize() override;

    /**
     * @brief Acquires SafeEffort on each selected joint that exposes it.
     * @throws std::runtime_error If a required acquisition fails.
     */
    void on_start() override;

    /** @brief Reads joint feedback, computes gravity effort, and publishes it. */
    void run() override;

    /** @brief Sends one zero-effort command before completing the stop. */
    void stopping() override;

    /** @brief Leaves the plugin running when joint safety triggers. */
    void on_safety_triggered() override;

private:
    /** @brief Sends the current effort buffer to the held SafeEffort resources. */
    void send_effort_reference();

    /// Matching robot-interface joints and HAL devices for the configured chains.
    std::vector<std::pair<RobotJoint*, Hal::JointBase*>> _joints;

    /// Joint handles that acquired SafeEffort during the current start.
    std::vector<std::pair<RobotJoint*, Hal::JointBase*>> _active_joints;

    /// Model-wide generalized effort buffer, sized to the velocity dimension.
    Eigen::VectorXd _g;
};

} // namespace XBot

#endif // XBOT2_EXAMPLES_GCOMP_EXAMPLE_H
