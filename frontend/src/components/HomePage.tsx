import { useCallback, useEffect, useRef, useState } from 'react'
import { getErrorMessage, requestText } from '../api'

type IrListItem = {
  id: number
  name: string
}

type IrListResponse = {
  data?: IrListItem[]
}

const HomePage = () => {
  const [idParam, setIdParam] = useState(1)
  const [result, setResult] = useState('')
  const [list, setList] = useState<IrListItem[]>([])
  const [openMenuId, setOpenMenuId] = useState<number | null>(null)
  const menuRef = useRef<HTMLDivElement | null>(null)

  const getList = useCallback(async () => {
    try {
      const response = await fetch('/api/ir/list')
      const body = await response.text()

      if (!response.ok) {
        throw new Error(`Error ${response.status}: ${body}`)
      }

      const payload = (body ? JSON.parse(body) : {}) as IrListResponse
      const sorted = [...(payload.data ?? [])].sort((a, b) => a.id - b.id)
      setList(sorted)
      setIdParam((sorted.at(-1)?.id ?? 0) + 1)
    } catch (error) {
      setResult(getErrorMessage(error))
    }
  }, [])

  useEffect(() => {
    void getList()
  }, [getList])

  useEffect(() => {
    const handleClickOutside = (event: MouseEvent) => {
      if (menuRef.current && !menuRef.current.contains(event.target as Node)) {
        setOpenMenuId(null)
      }
    }

    document.addEventListener('click', handleClickOutside)
    return () => document.removeEventListener('click', handleClickOutside)
  }, [])

  const request = useCallback(
    async (method: 'GET' | 'POST' | 'PUT' | 'DELETE', path: string, data?: unknown) => {
      try {
        setResult(await requestText(method, path, data))
        await getList()
      } catch (error) {
        setResult(getErrorMessage(error))
      }
    },
    [getList],
  )

  const updateName = (id: number, name: string) => {
    setList((currentList) =>
      currentList.map((item) => (item.id === id ? { ...item, name } : item)),
    )
  }

  const handleReceive = async () => {
    await request('GET', `/api/ir/recive/${idParam}`)
  }

  return (
    <div className="max-w-5xl mx-auto px-4 py-6 space-y-6">
      <header className="text-2xl font-semibold text-gray-800 border-b pb-2">
        ESP32 IR Remote
      </header>

      <section className="bg-white border rounded shadow p-4">
        <h2 className="text-lg font-bold mb-4 text-gray-700">IR リスト</h2>
        {list.length === 0 ? (
          <p className="text-sm text-gray-500">IRデータがありません</p>
        ) : (
          <ul className="space-y-4">
            {list.map((item) => {
              const inputId = `ir-name-${item.id}`
              const menuId = `ir-actions-menu-${item.id}`
              const itemLabel = item.name.trim() || `ID ${item.id}`

              return (
                <li key={item.id} className="flex items-center justify-between gap-4">
                  <label htmlFor={inputId} className="sr-only">
                    IR名 {item.id}
                  </label>
                  <input
                    id={inputId}
                    value={item.name}
                    onChange={(event) => updateName(item.id, event.target.value)}
                    placeholder="名前"
                    className="flex-1 border rounded px-3 py-1 text-sm"
                  />
                  <div className="flex items-center gap-2">
                    <button
                      type="button"
                      onClick={() => void request('GET', `/api/ir/send/${item.id}`)}
                      className="px-3 py-1 text-sm bg-blue-600 text-white rounded hover:bg-blue-700 transition"
                    >
                      送信
                    </button>

                    <div
                      ref={openMenuId === item.id ? menuRef : null}
                      className="relative"
                      onClick={(event) => event.stopPropagation()}
                    >
                      <button
                        type="button"
                        aria-label={`${itemLabel} の操作メニュー`}
                        aria-controls={menuId}
                        aria-haspopup="menu"
                        aria-expanded={openMenuId === item.id}
                        onClick={() =>
                          setOpenMenuId((currentId) => (currentId === item.id ? null : item.id))
                        }
                        className="cursor-pointer px-2 py-1 border rounded hover:bg-gray-100 transition"
                      >
                        ...
                      </button>
                      {openMenuId === item.id && (
                        <ul
                          id={menuId}
                          role="menu"
                          className="absolute z-10 right-0 mt-2 w-32 bg-white border rounded shadow text-sm text-gray-800"
                        >
                          <li role="none">
                            <button
                              type="button"
                              role="menuitem"
                              className="block w-full text-left px-4 py-2 hover:bg-gray-100"
                              onClick={() => {
                                setOpenMenuId(null)
                                void request('PUT', `/api/ir/data/${item.id}`, { name: item.name })
                              }}
                            >
                              名前の更新
                            </button>
                          </li>
                          <li role="none">
                            <button
                              type="button"
                              role="menuitem"
                              className="block w-full text-left px-4 py-2 hover:bg-gray-100"
                              onClick={() => {
                                setOpenMenuId(null)
                                if (window.confirm('本当に削除しますか？')) {
                                  void request('DELETE', `/api/ir/data/${item.id}`)
                                }
                              }}
                            >
                              削除
                            </button>
                          </li>
                          <li role="none">
                            <button
                              type="button"
                              role="menuitem"
                              className="block w-full text-left px-4 py-2 hover:bg-gray-100"
                              onClick={() => {
                                setOpenMenuId(null)
                                if (window.confirm('本当に再受信しますか？')) {
                                  void request('GET', `/api/ir/recive/${item.id}`)
                                }
                              }}
                            >
                              再受信
                            </button>
                          </li>
                        </ul>
                      )}
                    </div>
                  </div>
                </li>
              )
            })}
          </ul>
        )}
      </section>

      <section className="bg-white border rounded shadow p-4">
        <button
          type="button"
          onClick={() => void handleReceive()}
          className="px-4 py-2 bg-green-600 text-white rounded hover:bg-green-700 transition"
        >
          受信
        </button>
      </section>

      <section className="bg-white border rounded shadow p-6">
        <h2 className="text-lg font-bold text-gray-700 mb-2">結果</h2>
        <pre className="bg-gray-100 p-4 rounded text-sm overflow-x-auto">{result}</pre>
      </section>
    </div>
  )
}

export default HomePage
