import React from 'react';
import { Link } from 'react-router-dom';
import { FileQuestion, ArrowLeft } from 'lucide-react';
import { getDashboardPath, useAuth } from '../context/AuthContext';

export const NotFoundPage: React.FC = () => {
  const { user } = useAuth();
  return (
    <div className="min-h-screen flex items-center justify-center bg-slate-50 dark:bg-slate-950 p-6">
      <div className="text-center max-w-md">
        <div className="mx-auto w-14 h-14 rounded-2xl bg-indigo-50 dark:bg-indigo-950/60 text-indigo-600 dark:text-indigo-400 flex items-center justify-center mb-5">
          <FileQuestion className="w-7 h-7" />
        </div>
        <h1 className="text-3xl font-bold text-slate-900 dark:text-white">404 — Page Not Found</h1>
        <p className="mt-2 text-sm text-slate-500 dark:text-slate-400">
          The route you requested does not exist or has been moved.
        </p>
        <Link
          to={user ? getDashboardPath(user.role) : '/login'}
          className="mt-6 inline-flex items-center gap-2 px-4 py-2.5 rounded-lg bg-indigo-600 hover:bg-indigo-700 text-white text-sm font-medium"
        >
          <ArrowLeft className="w-4 h-4" />
          {user ? 'Back to Dashboard' : 'Go to Login'}
        </Link>
      </div>
    </div>
  );
};
