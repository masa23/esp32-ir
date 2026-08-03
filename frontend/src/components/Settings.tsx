import { useState } from 'react'
import { getErrorMessage, readResponseBody, requestText } from '../api'

type ConfigPayload = {
  ota_url?: unknown
  [key: string]: unknown
}

const isValidIP = (ip: string) =>
  /^(\d{1,3}\.){3}\d{1,3}$/.test(ip) &&
  ip.split('.').every((num) => Number(num) >= 0 && Number(num) <= 255)

const Settings = () => {
  const [result, setResult] = useState('')
  const [wifiSSID, setWifiSSID] = useState('')
  const [wifiPassword, setWifiPassword] = useState('')
  const [wifiIPAddress, setWifiIPAddress] = useState('')
  const [wifiGateway, setWifiGateway] = useState('')
  const [wifiSubnetMask, setWifiSubnetMask] = useState('')
  const [ssidError, setSsidError] = useState('')
  const [ipError, setIpError] = useState('')
  const [otaUrl, setOtaUrl] = useState('')
  const [otaPassword, setOtaPassword] = useState('')
  const [status, setStatus] = useState('')
  const [selectedFile, setSelectedFile] = useState<File | null>(null)

  const request = async (method: 'GET' | 'POST' | 'PUT' | 'DELETE', path: string, data?: unknown) => {
    try {
      setResult(await requestText(method, path, data))
    } catch (error) {
      setResult(getErrorMessage(error))
    }
  }

  const downloadConfig = async () => {
    try {
      const response = await fetch('/api/config')
      const body = await readResponseBody(response.clone())

      if (!response.ok) {
        throw new Error(`Error ${response.status}: ${body}`)
      }

      const url = URL.createObjectURL(await response.blob())
      const link = document.createElement('a')
      link.href = url
      link.setAttribute('download', 'config.json')
      document.body.appendChild(link)
      link.click()
      document.body.removeChild(link)
      URL.revokeObjectURL(url)
    } catch (error) {
      setResult(getErrorMessage(error))
    }
  }

  const uploadConfig = async (file: File) => {
    try {
      const json = JSON.parse(await file.text()) as ConfigPayload

      if (typeof json.ota_url === 'string') {
        setOtaUrl(json.ota_url)
      }

      setResult(await requestText('POST', '/api/config', json))
    } catch (error) {
      setResult(getErrorMessage(error))
    }
  }

  const handleFileUpload = () => {
    if (selectedFile) {
      void uploadConfig(selectedFile)
    } else {
      setResult('ファイルを選択してください')
    }
  }

  const getStatus = async () => {
    try {
      const response = await fetch('/api/status')
      const body = await readResponseBody(response)

      if (!response.ok) {
        throw new Error(`Error ${response.status}: ${body}`)
      }

      setStatus(body)
    } catch (error) {
      setStatus(getErrorMessage(error))
    }
  }

  const startOtaUpdate = () => {
    void request('POST', '/api/ota-update', {
      ota_url: otaUrl,
      password: otaPassword,
    })
  }

  const validateAndSubmitWifi = () => {
    setSsidError('')
    setIpError('')

    if (!wifiSSID.trim() || !wifiPassword.trim()) {
      setSsidError('SSIDとパスワードは必須です')
      return
    }

    if (![wifiIPAddress, wifiGateway, wifiSubnetMask].every(isValidIP)) {
      setIpError('IP/Gateway/Netmask は正しいIPv4形式で入力してください')
      return
    }

    void request('POST', '/api/wifi', {
      ssid: wifiSSID,
      password: wifiPassword,
      ipaddress: wifiIPAddress,
      gateway: wifiGateway,
      netmask: wifiSubnetMask,
    })
  }

  const isWifiValid =
    wifiSSID.trim() !== '' &&
    wifiPassword.trim() !== '' &&
    [wifiIPAddress, wifiGateway, wifiSubnetMask].every(isValidIP)

  const isOtaUrlValid = /^https?:\/\/.+/.test(otaUrl.trim()) && otaPassword.trim() !== ''

  return (
    <div className="max-w-5xl mx-auto px-4 py-6 space-y-6">
      <header className="text-2xl font-semibold text-gray-800 border-b pb-2">
        ESP32 IR Remote
      </header>

      <section className="bg-white border rounded shadow p-6 space-y-4">
        <h2 className="text-lg font-bold text-gray-700">Wi-Fi 設定</h2>
        <div className="grid grid-cols-1 md:grid-cols-2 gap-4">
          <input
            value={wifiSSID}
            onChange={(event) => setWifiSSID(event.target.value)}
            placeholder="SSID"
            className="border rounded px-3 py-2 w-full"
          />
          <input
            type="password"
            value={wifiPassword}
            onChange={(event) => setWifiPassword(event.target.value)}
            placeholder="Password"
            className="border rounded px-3 py-2 w-full"
          />
          <input
            value={wifiIPAddress}
            onChange={(event) => setWifiIPAddress(event.target.value)}
            placeholder="IP Address"
            className="border rounded px-3 py-2 w-full"
          />
          <input
            value={wifiGateway}
            onChange={(event) => setWifiGateway(event.target.value)}
            placeholder="Gateway"
            className="border rounded px-3 py-2 w-full"
          />
          <input
            value={wifiSubnetMask}
            onChange={(event) => setWifiSubnetMask(event.target.value)}
            placeholder="Subnet Mask"
            className="border rounded px-3 py-2 w-full"
          />
        </div>
        {ssidError && <p className="text-red-500 text-sm">{ssidError}</p>}
        {ipError && <p className="text-red-500 text-sm">{ipError}</p>}
        <button
          type="button"
          disabled={!isWifiValid}
          onClick={validateAndSubmitWifi}
          className="px-4 py-2 bg-blue-600 text-white rounded hover:bg-blue-700 transition disabled:opacity-50"
        >
          保存
        </button>
      </section>

      <section className="bg-white border rounded shadow p-6 space-y-4">
        <h2 className="text-lg font-bold text-gray-700">OTA 更新</h2>
        <div className="flex flex-col md:flex-row gap-3">
          <input
            value={otaUrl}
            onChange={(event) => setOtaUrl(event.target.value)}
            placeholder="Firmware URL"
            className="border rounded px-3 py-2 w-full"
          />
          <input
            type="password"
            value={otaPassword}
            onChange={(event) => setOtaPassword(event.target.value)}
            placeholder="OTA Password"
            className="border rounded px-3 py-2 w-full md:max-w-48"
          />
          <button
            type="button"
            disabled={!isOtaUrlValid}
            onClick={startOtaUpdate}
            className="px-4 py-2 bg-orange-600 text-white rounded hover:bg-orange-700 transition disabled:opacity-50"
          >
            更新開始
          </button>
          <button
            type="button"
            onClick={() => void getStatus()}
            className="px-4 py-2 bg-gray-700 text-white rounded hover:bg-gray-800 transition"
          >
            状態取得
          </button>
        </div>
        {status && <pre className="bg-gray-100 p-4 rounded text-sm overflow-x-auto">{status}</pre>}
      </section>

      <section className="bg-white border rounded shadow p-6 space-y-4">
        <h2 className="text-lg font-bold text-gray-700">設定ファイル</h2>
        <button
          type="button"
          onClick={() => void downloadConfig()}
          className="px-4 py-2 bg-gray-700 text-white rounded hover:bg-gray-800 transition"
        >
          設定をダウンロード
        </button>
        <input
          type="file"
          onChange={(event) => setSelectedFile(event.target.files?.[0] ?? null)}
          className="block mt-2"
        />
        <button
          type="button"
          onClick={handleFileUpload}
          className="px-4 py-2 bg-green-600 text-white rounded hover:bg-green-700 transition"
        >
          アップロード
        </button>
      </section>

      <section className="bg-white border rounded shadow p-6">
        <h2 className="text-lg font-bold text-gray-700 mb-2">結果</h2>
        <pre className="bg-gray-100 p-4 rounded text-sm overflow-x-auto">{result}</pre>
      </section>
    </div>
  )
}

export default Settings
