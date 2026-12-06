import React, { useEffect, useState } from 'react';
import { Search } from 'lucide-react';
import { apiFetch } from '../services/api';
import { AuditLog } from '../types';

export const AuditLogsPage: React.FC = () => {
  const [logs, setLogs] = useState<AuditLog[]>([]);
  const [filter, setFilter] = useState('');
  const [loading, setLoading] = useState(true);

  const load = async (q = '') => {
    setLoading(true);
    try {
      const url = q ? `/api/admin/audit-logs?action=${encodeURIComponent(q)}` : '/api/admin/audit-logs';
      const res = await apiFetch<{ logs: AuditLog[] }>(url);
      setLogs(res.logs);
    } finally {
      setLoading(false);
    }
  };

  useEffect(() => {
    load();
  }, []);

  return (
    <div className="space-y-6">
      <div>
        <h1 className="text-2xl font-bold text-slate-900 dark:text-white tracking-tight">Audit Logs</h1>
        <p className="text-sm text-slate-500 dark:text-slate-400">Immutable security and operational trail across EventFlow.</p>
      </div>

      <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm space-y-4">
        <div className="flex gap-2 max-w-md">
          <div className="relative flex-1">
            <Search className="w-4 h-4 text-slate-400 absolute left-3 top-1/2 -translate-y-1/2" />
            <input
              value={filter}
              onChange={(e) => setFilter(e.target.value)}
              placeholder="Filter by action (e.g. CHECKIN, EVENT, LOGIN)..."
              className="w-full pl-9 pr-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-slate-50 dark:bg-slate-800"
            />
          </div>
          <button onClick={() => load(filter)} className="px-4 py-2 rounded-lg bg-indigo-600 text-white text-xs font-medium">
            Filter
          </button>
        </div>

        {loading ? (
          <div className="py-8 text-center text-sm text-slate-500">Loading audit logs...</div>
        ) : (
          <div className="overflow-x-auto">
            <table className="w-full text-left text-xs">
              <thead>
                <tr className="border-b border-slate-200 dark:border-slate-800 text-slate-500">
                  <th className="py-2.5 pr-4 font-medium">Timestamp</th>
                  <th className="py-2.5 pr-4 font-medium">Action</th>
                  <th className="py-2.5 pr-4 font-medium">Actor</th>
                  <th className="py-2.5 pr-4 font-medium">Entity</th>
                  <th className="py-2.5 font-medium">Details</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-100 dark:divide-slate-800">
                {logs.map((l) => (
                  <tr key={l.id}>
                    <td className="py-2.5 pr-4 text-slate-500 whitespace-nowrap">{l.createdAt}</td>
                    <td className="py-2.5 pr-4 font-mono font-semibold text-indigo-600 dark:text-indigo-400">{l.action}</td>
                    <td className="py-2.5 pr-4 text-slate-700 dark:text-slate-300">{l.userEmail || 'system'}</td>
                    <td className="py-2.5 pr-4 text-slate-500">{l.entityType} #{l.entityId}</td>
                    <td className="py-2.5 font-mono text-[11px] text-slate-500 max-w-xs truncate">{JSON.stringify(l.details)}</td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        )}
      </div>
    </div>
  );
};
