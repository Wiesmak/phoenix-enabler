package io.github.wiesmak.phoenixenabler

import android.os.Process
import android.util.Log
import io.github.libxposed.api.XposedModule
import io.github.libxposed.api.XposedModuleInterface
import io.github.libxposed.api.XposedModuleInterface.ModuleLoadedParam
import io.github.libxposed.api.XposedModuleInterface.PackageReadyParam
import io.github.libxposed.api.XposedModuleInterface.HotReloadingParam
import io.github.libxposed.api.XposedModuleInterface.HotReloadedParam
import org.luckypray.dexkit.DexKitBridge

class ModuleMain : XposedModule() {

    companion object {
        private const val TAG = "PhoenixEnabler"
        private const val REVISION = 1
    }

    override fun onModuleLoaded(param: ModuleLoadedParam) {
        log(Log.INFO, "PhoenixEnabler", "Module loaded: ${param.processName}")
    }

    override fun onPackageLoaded(param: XposedModuleInterface.PackageLoadedParam) {
        if (param.packageName != "com.discord" || !param.isFirstPackage) {
            log(Log.WARN, "PhoenixEnabler", "Ignoring package: ${param.packageName}")
            return
        }

        log(Log.INFO, "PhoenixEnabler", "Package loaded: ${param.packageName}")

        System.loadLibrary("phoenix_unlock")

        log(Log.INFO, "PhoenixEnabler", "Loaded native library: phoenix_unlock")
    }

    override fun onPackageReady(param: PackageReadyParam) {
        if (param.packageName != "com.discord" || !param.isFirstPackage) {
            log(Log.WARN, "PhoenixEnabler", "Ignoring package: ${param.packageName}")
            return
        }

        try {
            System.loadLibrary("dexkit")

            DexKitBridge
                .create(param.applicationInfo.sourceDir)
                .use { bridge ->
                    val method = bridge.findMethod {
                        matcher {
                            returnType = "boolean"
                            usingStrings("Phoenix didn't stay up for 3 launches")
                        }
                    }.single().getMethodInstance(param.classLoader)

                    hook(method).intercept { true }

                    Log.i(TAG, "Hooked launcher: ${method.declaringClass.name}.${method.name}")
                }
        } catch (e: Throwable) {
            Log.e(TAG, "Failed to hook launcher", e)
        }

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