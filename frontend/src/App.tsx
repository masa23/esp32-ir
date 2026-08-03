import { useEffect, useState } from 'react'
import HomePage from './components/HomePage'
import Settings from './components/Settings'

const normalizePath = (pathname: string) => {
  const normalizedPath = pathname.replace(/\/+$/, '') || '/'

  return normalizedPath === '/setting' || normalizedPath === '/settings' ? '/setting' : '/'
}

const navLinkClass = (isActive: boolean) =>
  [
    'px-3 py-2 text-sm font-medium transition',
    isActive ? 'text-gray-950' : 'text-gray-600 hover:text-gray-950',
  ].join(' ')

function App() {
  const [activePath, setActivePath] = useState(() => normalizePath(window.location.pathname))

  useEffect(() => {
    const handlePopState = () => setActivePath(normalizePath(window.location.pathname))

    window.addEventListener('popstate', handlePopState)
    return () => window.removeEventListener('popstate', handlePopState)
  }, [])

  const navigate = (path: string) => {
    const nextPath = normalizePath(path)

    if (window.location.pathname !== nextPath) {
      window.history.pushState(null, '', nextPath)
    }

    setActivePath(nextPath)
  }

  return (
    <>
      <header className="bg-white border-b border-gray-200 px-6 py-4 flex items-center justify-between max-w-5xl mx-auto">
        <h1 className="text-xl font-semibold text-gray-900">ESP32 IR</h1>
        <nav className="flex items-center gap-3">
          <a
            href="/"
            onClick={(event) => {
              event.preventDefault()
              navigate('/')
            }}
            className={navLinkClass(activePath === '/')}
          >
            Home
          </a>
          <a
            href="/setting"
            onClick={(event) => {
              event.preventDefault()
              navigate('/setting')
            }}
            className={navLinkClass(activePath === '/setting')}
          >
            Settings
          </a>
        </nav>
      </header>

      <main className="max-w-5xl mx-auto p-6 bg-gray-50 min-h-screen">
        {activePath === '/setting' ? <Settings /> : <HomePage />}
      </main>
    </>
  )
}

export default App
