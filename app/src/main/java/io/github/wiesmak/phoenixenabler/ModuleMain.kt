package io.github.wiesmak.phoenixenabler

import android.os.Process
import android.util.Log
import io.github.libxposed.api.XposedModule
import io.github.libxposed.api.XposedModuleInterface.ModuleLoadedParam
import io.github.libxposed.api.XposedModuleInterface.PackageReadyParam
import io.github.libxposed.api.XposedModuleInterface.HotReloadingParam
import io.github.libxposed.api.XposedModuleInterface.HotReloadedParam

class ModuleMain : XposedModule() {

    companion object {
        private const val TAG = "PhoenixEnabler"
        private const val REVISION = 1
    }

    override fun onModuleLoaded(param: ModuleLoadedParam) {
        log(Log.INFO, "PhoenixEnabler", "Module loaded: ${param.processName}")
    }

    override fun onPackageReady(param: PackageReadyParam) {
        log(Log.INFO, "PhoenixEnabler", "Package ready: ${param.packageName}")
    }

    override fun onHotReloading(param: HotReloadingParam): Boolean {
        log(Log.INFO, TAG, "Unloading revision $REVISION")
        return true
    }

    override fun onHotReloaded(param: HotReloadedParam) {
        super.onHotReloaded(param)

        log(
            Log.INFO, TAG,
            "Hot reloaded revision $REVISION, PID=${Process.myPid()}"
        )
    }
}