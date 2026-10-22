'use client'

import { useTheme } from 'next-themes'
import { Toaster as Sonner, ToasterProps } from 'sonner'

const Toaster = ({ ...props }: ToasterProps) => {
  const { theme = 'system' } = useTheme()

  return (
    <Sonner
      theme={theme as ToasterProps['theme']}
      className="toaster group"
      toastOptions={{
        classNames: {
          success: 'lux-toast-success',
          error: 'lux-toast-error',
          info: 'lux-toast-info',
          warning: 'lux-toast-info',
        },
      }}
      style={
        {
          '--normal-bg': 'var(--lux-bg)',
          '--normal-text': 'var(--lux-text-primary)',
          '--normal-border': 'var(--lux-border)',
        } as React.CSSProperties
      }
      {...props}
    />
  )
}

export { Toaster }