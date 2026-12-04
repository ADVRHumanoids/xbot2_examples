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
 * The `~ramp_time` parameter sets the duration of each torque ramp in seconds.
 * It defaults to 2.0. A value of zero applies torque changes immediately.
 */
class GCompExample : public ControlPlugin
{
public:
    using ControlPlugin::ControlPlugin;

    /**
     * @brief Resolves the configured joints and allocates the effort buffer.
     * @return True on success, or false if the ramp time or chain selection
     *         is invalid.
     */
    bool on_initialize() override;

    /**
     * @brief Acquires SafeEffort on each selected joint that exposes it.
     * @throws std::runtime_error If a required acquisition fails or no joint
     *         acquires SafeEffort.
     */
    void on_start() override;

    /** @brief Ramps the live gravity effort from zero to full scale. */
    void starting() override;

    /** @brief Reads joint feedback, computes gravity effort, and publishes it. */
    void run() override;

    /** @brief Resets the timer for the stop ramp. */
    void on_stop() override;

    /**
     * @brief Ramps the live gravity effort to zero before completing the stop.
     * @note The multiplier decreases linearly from the last sent torque reference
     * (_g if startup completed) to zero over the configured ramp duration.
     */
    void stopping() override;

    /** @brief Leaves the plugin running when joint safety triggers. */
    void on_safety_triggered() override;

private:
    /**
     * @brief Computes the current ramp progress and advances the timer by one nominal control period.
     * @return Progress from 0.0 to 1.0, or 1.0 immediately when the ramp duration is zero.
     */
    double ramp_progress();

    /**
     * @brief Reads fresh joint feedback and publishes scaled gravity torque through SafeEffort.
     * @param scale Multiplier applied to the computed gravity torque.
     */
    void send_gravity_effort(double scale);

    /** @brief Sends the current effort buffer to the held SafeEffort resources. */
    void send_effort_reference();

    /// Matching robot-interface joints and HAL devices for the configured chains.
    std::vector<std::pair<RobotJoint*, Hal::JointBase*>> _joints;

    /// Joint handles that acquired SafeEffort during the current start.
    std::vector<std::pair<RobotJoint*, Hal::JointBase*>> _active_joints;

    /// Model-wide generalized effort buffer, sized to the velocity dimension.
    Eigen::VectorXd _g;

    /// Duration of each torque ramp in seconds. Zero applies the change immediately.
    double _ramp_time = 0.0;

    /// Elapsed time in seconds for the current ramp, advanced by the nominal control period.
    double _ramp_elapsed = 0.0;

    /// Last startup torque scale, used as the initial scale when stopping.
    double _start_scale = 0.0;
};

} // namespace XBot

#endif // XBOT2_EXAMPLES_GCOMP_EXAMPLE_H

