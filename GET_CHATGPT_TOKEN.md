# How to Get Your ChatGPT Access Token

Follow these steps to get your ChatGPT session token:

## Step 1: Login to ChatGPT

1. Open your browser
2. Go to https://chatgpt.com
3. Login with your account (make sure you're logged in)

## Step 2: Get Access Token

### Method 1: From API Endpoint (Easiest)

1. While logged into ChatGPT, open a new tab
2. Go to: https://chatgpt.com/api/auth/session
3. You'll see JSON like this:
```json
{
  "user": {...},
  "expires": "...",
  "accessToken": "eyJhbGciOiJSUzI1NiIsInR5cCI6IkpXVCIsImtpZCI6Ik1UaEVOVUpHTkVNMVFURTRNMEZCTWpkQ05UZzVNRFUxUlRVd1FVSkRNRU13UmtGRVFrRXpSZyJ9..."
}
```
4. Copy the **entire** `accessToken` value (it's very long!)

### Method 2: From Browser DevTools

1. On chatgpt.com, press F12 to open DevTools
2. Go to **Application** tab (Chrome) or **Storage** tab (Firefox)
3. Click **Cookies** → **https://chatgpt.com**
4. Find cookie named: `__Secure-next-auth.session-token`
5. Copy its **Value**

## Step 3: Add to .env File

1. Open `.env` file in your aether_os directory
2. Replace `your_access_token_here` with your token:

```bash
CHATGPT_ACCESS_TOKEN=eyJhbGciOiJSUzI1NiIsInR5cCI6IkpXVCIsImtpZCI6Ik1UaEVOVUpHTkVNMVFURTRNMEZCTWpkQ05UZzVNRFUxUlRVd1FVSkRNRU13UmtGRVFrRXpSZyJ9...
```

3. Save the file

## Step 4: Restart Aether

```bash
./start_aether.sh
```

## Important Notes

⚠️ **Token Expiration**
- Tokens expire after ~1 month
- If Aether stops working, get a new token

⚠️ **Keep it Secret**
- Don't share your token
- Don't commit .env to git
- Token gives full access to your ChatGPT account

⚠️ **ChatGPT Plus**
- If you have ChatGPT Plus, you'll get GPT-4 responses
- If you have free tier, you'll get GPT-3.5 responses

## Troubleshooting

**"Invalid token" error:**
- Token expired - get a new one
- Make sure you copied the entire token (it's very long!)

**"Unauthorized" error:**
- You're not logged into ChatGPT
- Login and get a fresh token

**Still not working:**
- Clear browser cookies and login again
- Try Method 1 (API endpoint) instead of Method 2

---

Once you add the token, Aether will use your ChatGPT session for free! 🎉
