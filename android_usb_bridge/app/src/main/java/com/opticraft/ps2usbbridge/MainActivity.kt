package com.opticraft.ps2usbbridge

import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.hardware.usb.UsbAccessory
import android.hardware.usb.UsbManager
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.widget.Button
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat

class MainActivity : AppCompatActivity() {

    private companion object {
        const val ACTION_USB_PERMISSION = "com.opticraft.ps2usbbridge.USB_PERMISSION"
    }

    private lateinit var tvStatus: TextView
    private lateinit var tvStats: TextView
    private lateinit var btnDisconnect: Button
    private lateinit var usbManager: UsbManager
    private val uiHandler = Handler(Looper.getMainLooper())

    private val uiRefresh = object : Runnable {
        override fun run() {
            tvStatus.text = UsbBridgeService.statusText.get()
            tvStats.text = "الاتصالات النشطة: ${UsbBridgeService.activeSockets.get()} | " +
                "إرسال للإنترنت: ${UsbBridgeService.txBytes.get() / 1024} KB (${UsbBridgeService.txBytes.get()} B) | " +
                "استقبال للعبة: ${UsbBridgeService.rxBytes.get() / 1024} KB (${UsbBridgeService.rxBytes.get()} B)"
            uiHandler.postDelayed(this, 200)
        }
    }

    private val usbReceiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context, intent: Intent) {
            when (intent.action) {
                ACTION_USB_PERMISSION -> {
                    val granted = intent.getBooleanExtra(UsbManager.EXTRA_PERMISSION_GRANTED, false)
                    val accessory: UsbAccessory? = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                        intent.getParcelableExtra(UsbManager.EXTRA_ACCESSORY, UsbAccessory::class.java)
                    } else {
                        @Suppress("DEPRECATION")
                        intent.getParcelableExtra(UsbManager.EXTRA_ACCESSORY)
                    }
                    if (granted && accessory != null) {
                        startBridgeService(accessory)
                    } else {
                        UsbBridgeService.statusText.set("تم رفض إذن USB")
                    }
                }
                UsbManager.ACTION_USB_ACCESSORY_DETACHED -> {
                    stopService(Intent(this@MainActivity, UsbBridgeService::class.java).apply {
                        action = UsbBridgeService.ACTION_STOP
                    })
                }
            }
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        tvStatus = findViewById(R.id.tvStatus)
        tvStats = findViewById(R.id.tvStats)
        btnDisconnect = findViewById(R.id.btnDisconnect)
        usbManager = getSystemService(USB_SERVICE) as UsbManager

        btnDisconnect.setOnClickListener {
            startService(Intent(this, UsbBridgeService::class.java).apply {
                action = UsbBridgeService.ACTION_STOP
            })
        }

        val filter = IntentFilter().apply {
            addAction(ACTION_USB_PERMISSION)
            addAction(UsbManager.ACTION_USB_ACCESSORY_DETACHED)
        }
        ContextCompat.registerReceiver(this, usbReceiver, filter, ContextCompat.RECEIVER_NOT_EXPORTED)

        handleAccessoryIntent(intent)
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        handleAccessoryIntent(intent)
    }

    private fun handleAccessoryIntent(intent: Intent?) {
        val attached: UsbAccessory? = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            intent?.getParcelableExtra(UsbManager.EXTRA_ACCESSORY, UsbAccessory::class.java)
        } else {
            @Suppress("DEPRECATION")
            intent?.getParcelableExtra(UsbManager.EXTRA_ACCESSORY)
        }
        val target = attached ?: usbManager.accessoryList?.firstOrNull() ?: return

        if (usbManager.hasPermission(target)) {
            startBridgeService(target)
        } else {
            val pi = PendingIntent.getBroadcast(
                this, 0, Intent(ACTION_USB_PERMISSION),
                PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
            )
            usbManager.requestPermission(target, pi)
        }
    }

    private fun startBridgeService(accessory: UsbAccessory) {
        val svcIntent = Intent(this, UsbBridgeService::class.java).apply {
            action = UsbBridgeService.ACTION_START
            putExtra(UsbBridgeService.EXTRA_ACCESSORY, accessory)
        }
        ContextCompat.startForegroundService(this, svcIntent)
    }

    override fun onResume() {
        super.onResume()
        uiHandler.post(uiRefresh)
    }

    override fun onPause() {
        uiHandler.removeCallbacks(uiRefresh)
        super.onPause()
    }

    override fun onDestroy() {
        unregisterReceiver(usbReceiver)
        super.onDestroy()
    }
}
