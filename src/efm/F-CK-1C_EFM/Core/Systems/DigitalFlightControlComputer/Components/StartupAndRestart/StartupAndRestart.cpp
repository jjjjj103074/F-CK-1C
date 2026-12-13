#include "StartupAndRestart.h"

#include "../Executive/Executive.h"

namespace Core::Systems::Dflcc
{
StartupAndRestart::StartupAndRestart(Executive& executive)
    : executive_(executive)
{
}

void StartupAndRestart::start()
{
	executive_.start();
}
}
