export type HttpMethod = 'GET' | 'POST' | 'PUT' | 'DELETE'

export const readResponseBody = async (response: Response): Promise<string> => {
  const text = await response.text()

  if (!text) {
    return ''
  }

  try {
    return JSON.stringify(JSON.parse(text), null, 2)
  } catch {
    return text
  }
}

export const requestText = async (
  method: HttpMethod,
  path: string,
  data?: unknown,
): Promise<string> => {
  const response = await fetch(path, {
    method,
    headers: data === undefined ? undefined : { 'Content-Type': 'application/json' },
    body: data === undefined ? undefined : JSON.stringify(data),
  })
  const body = await readResponseBody(response)

  if (!response.ok) {
    throw new Error(`Error ${response.status}: ${body}`)
  }

  return body
}

export const getErrorMessage = (error: unknown): string => {
  return error instanceof Error ? error.message : String(error)
}
