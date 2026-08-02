<script setup lang="ts">
import { ref, computed } from 'vue'
import axios from 'axios'

const result = ref('')
const wifiSSID = ref('')
const wifiPassword = ref('')
const wifiIPAddress = ref('')
const wifiGateway = ref('')
const wifiSubnetMask = ref('')
const ssidError = ref('')
const ipError = ref('')
const otaUrl = ref('')
const otaPassword = ref('')
const status = ref('')

const selectedFile = ref<File | null>(null)

const handleFileUpload = () => {
  if (selectedFile.value) {
    uploadConfig(selectedFile.value)
  } else {
    result.value = 'ファイルを選択してください'
  }
}

const downloadConfig = async () => {
  try {
    const res = await axios.get('/api/config', { responseType: 'blob' })
    const url = URL.createObjectURL(new Blob([res.data]))
    const link = document.createElement('a')
    link.href = url
    link.setAttribute('download', 'config.json')
    document.body.appendChild(link)
    link.click()
  } catch (e: any) {
    result.value = e.response
      ? `Error ${e.response.status}: ${JSON.stringify(e.response.data)}`
      : 'Error: ' + e.message
  }
}

const uploadConfig = async (file: File) => {
  try {
    const json = JSON.parse(await file.text())
    otaUrl.value = json.ota_url ?? otaUrl.value
    const res = await axios.post('/api/config', json)
    result.value = res.data
  } catch (e: any) {
    result.value = e.response
      ? `Error ${e.response.status}: ${JSON.stringify(e.response.data)}`
      : 'Error: ' + e.message
  }
}

const getStatus = async () => {
  try {
    const res = await axios.get('/api/status')
    status.value = JSON.stringify(res.data, null, 2)
  } catch (e: any) {
    status.value = e.response
      ? `Error ${e.response.status}: ${JSON.stringify(e.response.data)}`
      : 'Error: ' + e.message
  }
}

const startOtaUpdate = async () => {
  request('post', '/api/ota-update', {
    ota_url: otaUrl.value,
    password: otaPassword.value,
  })
}


const isValidIP = (ip: string) =>
  /^(\d{1,3}\.){3}\d{1,3}$/.test(ip) && ip.split('.').every(num => +num >= 0 && +num <= 255)

const validateAndSubmitWifi = () => {
  ssidError.value = ''
  ipError.value = ''

  if (!wifiSSID.value.trim() || !wifiPassword.value.trim()) {
    ssidError.value = 'SSIDとパスワードは必須です'
    return
  }
  if (![wifiIPAddress.value, wifiGateway.value, wifiSubnetMask.value].every(isValidIP)) {
    ipError.value = 'IP/Gateway/Netmask は正しいIPv4形式で入力してください'
    return
  }

  request('post', '/api/wifi', {
    ssid: wifiSSID.value,
    password: wifiPassword.value,
    ipaddress: wifiIPAddress.value,
    gateway: wifiGateway.value,
    netmask: wifiSubnetMask.value
  })
}

const request = async (method: 'get' | 'post' | 'put' | 'delete', path: string, data?: any) => {
  try {
    const res = await axios({ method, url: path, data })
    result.value = res.data
  } catch (e: any) {
    result.value = e.response
      ? `Error ${e.response.status}: ${JSON.stringify(e.response.data)}`
      : 'Error: ' + e.message
  }
}

const isWifiValid = computed(() => {
  return wifiSSID.value.trim() !== '' &&
    wifiPassword.value.trim() !== '' &&
    [wifiIPAddress.value, wifiGateway.value, wifiSubnetMask.value].every(isValidIP)
})

const isOtaUrlValid = computed(() => {
  return /^https?:\/\/.+/.test(otaUrl.value.trim()) && otaPassword.value.trim() !== ''
})


</script>

<template>
  <div class="max-w-5xl mx-auto px-4 py-6 space-y-6">
    <!-- ヘッダー -->
    <header class="text-2xl font-semibold text-gray-800 border-b pb-2">
      ESP32 IR Remote
    </header>

    <!-- Wi-Fi設定 -->
    <section class="bg-white border rounded shadow p-6 space-y-4">
      <h2 class="text-lg font-bold text-gray-700">Wi-Fi 設定</h2>
      <div class="grid grid-cols-1 md:grid-cols-2 gap-4">
        <input v-model="wifiSSID" placeholder="SSID" class="border rounded px-3 py-2 w-full" />
        <input type="password" v-model="wifiPassword" placeholder="Password" class="border rounded px-3 py-2 w-full" />
        <input v-model="wifiIPAddress" placeholder="IP Address" class="border rounded px-3 py-2 w-full" />
        <input v-model="wifiGateway" placeholder="Gateway" class="border rounded px-3 py-2 w-full" />
        <input v-model="wifiSubnetMask" placeholder="Subnet Mask" class="border rounded px-3 py-2 w-full" />
      </div>
      <p v-if="ssidError" class="text-red-500 text-sm">{{ ssidError }}</p>
      <p v-if="ipError" class="text-red-500 text-sm">{{ ipError }}</p>
      <button :disabled="!isWifiValid" @click="validateAndSubmitWifi"
        class="px-4 py-2 bg-blue-600 text-white rounded hover:bg-blue-700 transition disabled:opacity-50">
        保存
      </button>
    </section>

    <!-- OTA更新 -->
    <section class="bg-white border rounded shadow p-6 space-y-4">
      <h2 class="text-lg font-bold text-gray-700">OTA 更新</h2>
      <div class="flex flex-col md:flex-row gap-3">
        <input v-model="otaUrl" placeholder="Firmware URL" class="border rounded px-3 py-2 w-full" />
        <input type="password" v-model="otaPassword" placeholder="OTA Password" class="border rounded px-3 py-2 w-full md:max-w-48" />
        <button :disabled="!isOtaUrlValid" @click="startOtaUpdate"
          class="px-4 py-2 bg-orange-600 text-white rounded hover:bg-orange-700 transition disabled:opacity-50">
          更新開始
        </button>
        <button @click="getStatus" class="px-4 py-2 bg-gray-700 text-white rounded hover:bg-gray-800 transition">
          状態取得
        </button>
      </div>
      <pre v-if="status" class="bg-gray-100 p-4 rounded text-sm overflow-x-auto">{{ status }}</pre>
    </section>

    <!-- 設定ファイル -->
    <section class="bg-white border rounded shadow p-6 space-y-4">
      <h2 class="text-lg font-bold text-gray-700">設定ファイル</h2>
      <button @click="downloadConfig" class="px-4 py-2 bg-gray-700 text-white rounded hover:bg-gray-800 transition">
        設定をダウンロード
      </button>
      <input type="file" @change="e => { selectedFile = (e.target as HTMLInputElement).files?.[0] ?? null }"
        class="block mt-2" />
      <button @click="handleFileUpload" class="px-4 py-2 bg-green-600 text-white rounded hover:bg-green-700 transition">
        アップロード
      </button>
    </section>

    <!-- 結果表示 -->
    <section class="bg-white border rounded shadow p-6">
      <h2 class="text-lg font-bold text-gray-700 mb-2">結果</h2>
      <pre class="bg-gray-100 p-4 rounded text-sm overflow-x-auto">{{ result }}</pre>
    </section>
  </div>
</template>
