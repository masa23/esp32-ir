<script setup lang="ts">
import { ref, onMounted, onBeforeUnmount } from 'vue'
import axios from 'axios'

const idParam = ref(1)
const result = ref('')

type ListItem = { id: number; name: string }
const list = ref<ListItem[]>([])

onMounted(() => {
  getList()
  document.addEventListener('click', handleClickOutside)
})

onBeforeUnmount(() => {
  document.removeEventListener('click', handleClickOutside)
})

const dropdownRefs = ref<HTMLDetailsElement[]>([])

const setDropdownRef = (el: HTMLDetailsElement | null) => {
  if (el && !dropdownRefs.value.includes(el)) {
    dropdownRefs.value.push(el)
  }
}

const handleClickOutside = (event: MouseEvent) => {
  dropdownRefs.value.forEach(el => {
    if (el && !el.contains(event.target as Node)) {
      el.removeAttribute('open')
    }
  })
}

const getList = async () => {
  try {
    const res = await axios.get('/api/ir/list')
    const sorted = res.data.data.sort((a: ListItem, b: ListItem) => a.id - b.id)
    list.value = sorted
    idParam.value = (sorted.at(-1)?.id ?? 0) + 1
  } catch (e: any) {
    result.value = e.response
      ? `Error ${e.response.status}: ${JSON.stringify(e.response.data)}`
      : 'Error: ' + e.message
  }
}

const request = async (method: 'get' | 'post' | 'put' | 'delete', path: string, data?: any) => {
  try {
    const res = await axios({ method, url: path, data })
    result.value = res.data
    getList()
  } catch (e: any) {
    result.value = e.response
      ? `Error ${e.response.status}: ${JSON.stringify(e.response.data)}`
      : 'Error: ' + e.message
  }
}

const confirm = (message: string) => {
  return window.confirm(message)
}
</script>

<template>
  <div class="max-w-5xl mx-auto px-4 py-6 space-y-6">
    <!-- ヘッダー -->
    <header class="text-2xl font-semibold text-gray-800 border-b pb-2">
      ESP32 IR Remote
    </header>

    <!-- IRリスト -->
    <section class="bg-white border rounded shadow p-4">
      <h2 class="text-lg font-bold mb-4 text-gray-700">IR リスト</h2>
      <ul class="space-y-4">
        <li v-for="(item, i) in list" :key="item.id" class="flex items-center justify-between gap-4">
          <input v-model="item.name" placeholder="名前" class="flex-1 border rounded px-3 py-1 text-sm" />
          <div class="flex items-center gap-2">
            <button @click="request('get', `/api/ir/send/${item.id}`)"
              class="px-3 py-1 text-sm bg-blue-600 text-white rounded hover:bg-blue-700 transition">
              送信
            </button>

            <div class="relative" @click.stop>
              <details class="group" ref="setDropdownRef">
                <summary class="cursor-pointer px-2 py-1 border rounded hover:bg-gray-100 transition">⋯</summary>
                <ul class="absolute z-10 right-0 mt-2 w-32 bg-white border rounded shadow text-sm text-gray-800">
                  <li>
                    <button class="block w-full text-left px-4 py-2 hover:bg-gray-100"
                      @click="request('put', `/api/ir/data/${item.id}`, { name: item.name })">
                      名前の更新
                    </button>
                  </li>
                  <li>
                    <button class="block w-full text-left px-4 py-2 hover:bg-gray-100"
                      @click="confirm('本当に削除しますか？') && request('delete', `/api/ir/data/${item.id}`)">
                      削除
                    </button>
                  </li>
                  <li>
                    <button class="block w-full text-left px-4 py-2 hover:bg-gray-100"
                      @click="confirm('本当に再受信しますか？') && request('get', `/api/ir/recive/${item.id}`)">
                      再受信
                    </button>
                  </li>
                </ul>
              </details>
            </div>
          </div>
        </li>
      </ul>
    </section>

    <!-- 受信ボタン -->
    <section class="bg-white border rounded shadow p-4">
      <button @click="request('get', `/api/ir/recive/${idParam}`)"
        class="px-4 py-2 bg-green-600 text-white rounded hover:bg-green-700 transition">
        受信
      </button>
    </section>

    <!-- 結果表示 -->
    <section class="bg-white border rounded shadow p-6">
      <h2 class="text-lg font-bold text-gray-700 mb-2">結果</h2>
      <pre class="bg-gray-100 p-4 rounded text-sm overflow-x-auto">{{ result }}</pre>
    </section>
  </div>
</template>
