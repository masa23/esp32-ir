<script setup lang="ts">
import { RouterLink, RouterView } from 'vue-router'
</script>

<template>
  <!-- Header -->
  <header class="bg-white border-b border-gray-200 px-6 py-4 flex items-center justify-between max-w-5xl mx-auto">
    <h1 class="text-xl font-semibold text-gray-900">ESP32 IR</h1>
    <nav class="space-x-6 text-sm font-medium">
      <RouterLink to="/" class="text-gray-600 hover:text-black transition">Home</RouterLink>
      <RouterLink to="/setting" class="text-gray-600 hover:text-black transition">Settings</RouterLink>
    </nav>
  </header>

  <!-- Main -->
  <main class="max-w-5xl mx-auto p-6 bg-gray-50 min-h-screen">
    <RouterView />
  </main>
</template>
