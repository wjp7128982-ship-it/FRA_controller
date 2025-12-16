module.exports = {
  content: [
    "./index.html",
    "./src/renderer/**/*.{js,ts,jsx,tsx}",
  ],
  theme: {
    extend: {
      fontFamily: {
        sans: ['Inter', 'sans-serif'],
        mono: ['JetBrains Mono', 'monospace'],
      },
      animation: {
        'fade-in': 'fadeIn 0.5s ease-out',
        'slide-in-from-bottom-6': 'slideInBottom 0.5s ease-out',
      },
      keyframes: {
        fadeIn: {
          '0%': { opacity: '0' },
          '100%': { opacity: '1' },
        },
        slideInBottom: {
          '0%': { transform: 'translateY(1.5rem)', opacity: '0' },
          '100%': { transform: 'translateY(0)', opacity: '1' },
        }
      }
    },
  },
  plugins: [],
  safelist: [
    // explicit safelist for dynamic color classes used by components
    'border-emerald-400', 'focus:border-emerald-400', 'ring-emerald-200', 'focus:ring-emerald-200',
    'border-green-400', 'focus:border-green-400', 'ring-green-200', 'focus:ring-green-200',
    'border-indigo-400', 'focus:border-indigo-400', 'ring-indigo-200', 'focus:ring-indigo-200',
    'border-blue-400', 'focus:border-blue-400', 'ring-blue-200', 'focus:ring-blue-200',
  ],
}