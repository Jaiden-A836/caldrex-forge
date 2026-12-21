def can_build(env, platform):
    if env["disable_navigation_3d"]:
        return False

    if not env["forge_native_only"]:
        env.module_add_dependencies("navigation", ["csg", "gridmap"], True)
    return True


def configure(env):
    pass
