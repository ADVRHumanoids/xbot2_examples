#include "gcomp_example.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace XBot {

bool GCompExample::on_initialize()
{
    _ramp_time = getParamOr("~ramp_time", 2.0);
    if(!std::isfinite(_ramp_time) || _ramp_time < 0.0 ||
       (_ramp_time > 0.0 && !isPeriodic()))
    {
        jerror("~ramp_time must be finite and non-negative, and a positive ramp requires a periodic thread");
        return false;
    }

    std::vector<std::string> enabled_chains;
    if(!getParam("~enabled_chains", enabled_chains))
    {
        jerror("no chain enabled (parameter ~enabled_chains is empty)");
        return false;
    }

    std::vector<std::string> filtered_joints;

    for (const auto& ch : enabled_chains)
    {
        if (!_robot->hasChain(ch))
        {
            jerror("enabled chain '{}' is not defined in the SRDF 'chains' group", ch);
            return false;
        }

        for (const auto& jn : _robot->getChain(ch)->getJointNames())
        {
            jhigh().jinfo("enabling joint {} (matched chain {})", jn, ch);
            filtered_joints.push_back(jn);
        }
    }

    jhigh().jinfo("OnInitialize: END MATCHING JOINTS - CHAIN");

    for(auto uj : filtered_joints)
    {
        auto robot_joint = _robot->getJoint(uj).get();
        auto hal_joint = _robot->getDeviceInstance<Hal::JointBase>(uj);

        if(!hal_joint)
        {
            continue;
        }

        jinfo("found joint {} in urdf and hal", uj);

        if(robot_joint->getType() == urdf::Joint::REVOLUTE ||
            robot_joint->getType() == urdf::Joint::PRISMATIC)
        {
            _joints.push_back(std::make_pair(robot_joint, hal_joint));
        }
    }

    // Allocate one effort entry per model velocity coordinate during initialization.
    _g.setZero(_robot->getNv());
    _active_joints.reserve(_joints.size());
    return true;
}

void GCompExample::on_start()
{
    jhigh().jinfo("GCompExample is starting");
    _active_joints.clear();

    // acquire resource "SafeEffort" for all joints
    // this is done so that this torque is always applied - even in safe state - summed with
    // the effort reference from other plugins
    for(auto& [robot_joint, hal_joint] : _joints)
    {
        bool exists = hal_joint->resource_exists(Hal::JointBase::Resource::SafeEffort);

        if(!exists)
        {
            jwarn("resource {} does not exist for joint {}",
                Hal::JointBase::Resource::SafeEffort, hal_joint->get_name());

            continue;
        }

        bool ok = hal_joint->try_acquire_resource(Hal::JointBase::Resource::SafeEffort, getName());

        if(!ok)
        {
            jerror("failed to acquire resource for joint {}", hal_joint->get_name());
            throw std::runtime_error("failed to acquire resource");
        }

        _active_joints.emplace_back(robot_joint, hal_joint);
    }

    if(_active_joints.empty())
    {
        jwarn("GCompExample cannot start because no joints acquired SafeEffort");
        throw std::runtime_error("no joints acquired SafeEffort");
    }

    _ramp_elapsed = 0.0;
    _start_scale = 0.0;
}

void GCompExample::starting()
{
    _start_scale = ramp_progress();
    send_gravity_effort(_start_scale);

    if(_start_scale >= 1.0)
    {
        jhigh().jinfo("GCompExample started");
        start_completed();
    }
}

void GCompExample::run()
{
    send_gravity_effort(1.0);
}

void GCompExample::on_stop()
{
    _ramp_elapsed = 0.0;
}

void GCompExample::stopping()
{
    const double progress = ramp_progress();
    if(progress < 1.0)
    {
        send_gravity_effort((1.0 - progress) * _start_scale);
        return;
    }

    _g.setZero();
    send_effort_reference();
    _active_joints.clear();
    stop_completed();
}

void GCompExample::on_safety_triggered()
{
    // noop
}

double GCompExample::ramp_progress()
{
    if(_ramp_time == 0.0)
    {
        return 1.0;
    }

    const double progress = std::min(_ramp_elapsed / _ramp_time, 1.0);
    _ramp_elapsed += getPeriodSec();
    return progress;
}

void GCompExample::send_gravity_effort(double scale)
{
    _robot->sense();
    _robot->computeGravityCompensation(_g);
    _g *= scale;
    send_effort_reference();
}

void GCompExample::send_effort_reference()
{
    _robot->setEffortReference(_g);

    for(const auto& [robot_joint, hal_joint] : _active_joints)
    {
        hal_joint->set_safe_tor_ref(robot_joint->getEffortReference()[0]);
        hal_joint->move();
    }
}

} // namespace XBot

XBOT2_REGISTER_PLUGIN(XBot::GCompExample, gcomp_example)
