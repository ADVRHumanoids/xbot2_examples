#include "gcomp_example.h"

#include <stdexcept>
#include <string>

namespace XBot {

bool GCompExample::on_initialize()
{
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

    for (auto& jn : filtered_joints)
    {
        jhigh().jinfo("Tutti i giunti: {}", jn);
    }


    // Allocate one effort entry per model velocity coordinate during initialization.
    _g.setZero(_robot->getNv());
    _active_joints.reserve(_joints.size());
    return true;
}

void GCompExample::on_start()
{
    jhigh().jinfo("GCompExample started");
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
}

void GCompExample::run()
{
    _robot->sense();
    _robot->computeGravityCompensation(_g);
    send_effort_reference();
}

void GCompExample::stopping()
{
    _g.setZero();
    send_effort_reference();
    _active_joints.clear();
    stop_completed();
}

void GCompExample::on_safety_triggered()
{
    // noop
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
