package com.thucung.tram

import android.Manifest
import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothSocket
import android.content.Context
import android.content.pm.PackageManager
import android.os.Build
import androidx.core.content.ContextCompat
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.io.IOException
import java.util.UUID

/** Kết nối Bluetooth cổ điển (SPP) tới HC-05: mở socket, gửi chữ, đọc từng dòng. */
class KetNoiHC05(private val adapter: BluetoothAdapter) {

    @Volatile
    private var socket: BluetoothSocket? = null

    @Volatile
    private var daDong = false

    /** Nối tới HC-05 đã ghép đôi. Ném IOException nếu không nối được. */
    @SuppressLint("MissingPermission")       // MainActivity đã xin quyền trước khi gọi
    suspend fun ketNoi(diaChi: String) = withContext(Dispatchers.IO) {
        daDong = false
        val thietBi = adapter.getRemoteDevice(diaChi)
        try {
            mo { thietBi.createRfcommSocketToServiceRecord(SPP) }
        } catch (e: IOException) {
            if (daDong) throw e              // người dùng bấm Ngắt khi đang nối
            // Một số HC-05 bản sao không chấp nhận kênh bảo mật
            mo { thietBi.createInsecureRfcommSocketToServiceRecord(SPP) }
        }
    }

    @SuppressLint("MissingPermission")
    private fun mo(tao: () -> BluetoothSocket) {
        val s = tao()
        socket = s                           // gán trước connect() để dong() huỷ được lúc đang nối
        try {
            s.connect()
        } catch (e: IOException) {
            runCatching { s.close() }
            throw e
        }
    }

    suspend fun gui(chu: String) = withContext(Dispatchers.IO) {
        val s = socket ?: throw IOException("Chưa kết nối")
        synchronized(s) {
            s.outputStream.write(chu.toByteArray(Charsets.US_ASCII))
            s.outputStream.flush()
        }
    }

    /** Đọc mãi cho tới khi mất kết nối (ném IOException). [nhan] được gọi ở luồng giao diện. */
    suspend fun docMai(nhan: (String) -> Unit) = withContext(Dispatchers.IO) {
        val vao = socket?.inputStream ?: throw IOException("Chưa kết nối")
        val khoi = ByteArray(256)
        val dong = StringBuilder()
        while (true) {
            val n = vao.read(khoi)
            if (n < 0) throw IOException("HC-05 đã đóng kết nối")
            for (i in 0 until n) {
                val c = (khoi[i].toInt() and 0xFF).toChar()
                if (c == '\n') {
                    val xong = dong.toString().trim()
                    dong.clear()
                    if (xong.isNotEmpty()) withContext(Dispatchers.Main) { nhan(xong) }
                } else if (dong.length < 300) {
                    dong.append(c)
                }
            }
        }
    }

    fun dong() {
        daDong = true
        runCatching { socket?.close() }
        socket = null
    }

    companion object {
        /** UUID chuẩn của dịch vụ cổng nối tiếp (SPP) mà HC-05 dùng. */
        private val SPP: UUID = UUID.fromString("00001101-0000-1000-8000-00805F9B34FB")

        /** Android 11 trở xuống không cần hỏi; từ Android 12 phải có quyền Thiết bị ở gần. */
        fun coQuyen(context: Context): Boolean {
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.S) return true
            val q = ContextCompat.checkSelfPermission(context, Manifest.permission.BLUETOOTH_CONNECT)
            return q == PackageManager.PERMISSION_GRANTED
        }

        /** Các thiết bị đã ghép đôi, HC-05 / HC-06 xếp lên đầu. */
        @SuppressLint("MissingPermission")
        fun daGhepDoi(adapter: BluetoothAdapter): List<BluetoothDevice> =
            adapter.bondedDevices.orEmpty()
                .sortedByDescending { it.name.orEmpty().uppercase().startsWith("HC-") }
    }
}
